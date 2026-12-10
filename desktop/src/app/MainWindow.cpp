#include "app/MainWindow.h"

#include "app/ImagePane.h"

#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

namespace bsv {
namespace {

QLabel* makeChip(const QString& text, QWidget* parent)
{
    auto* chip = new QLabel(text, parent);
    chip->setObjectName(QStringLiteral("statusChip"));
    chip->setAlignment(Qt::AlignCenter);
    return chip;
}

QLabel* addField(QGridLayout* grid, int row, const QString& key)
{
    auto* name = new QLabel(key);
    name->setObjectName(QStringLiteral("fieldKey"));
    name->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    auto* value = new QLabel(QStringLiteral("—"));
    value->setObjectName(QStringLiteral("fieldValue"));
    value->setWordWrap(true);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    grid->addWidget(name, row, 0, Qt::AlignTop);
    grid->addWidget(value, row, 1);
    return value;
}

QString workpieceIdNow()
{
    return QStringLiteral("WP-") + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss-zzz"));
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
    , m_acquisition(std::make_unique<FileImageAcquisition>())
    , m_algorithm(std::make_unique<StubAlgorithmService>())
    , m_decision(std::make_unique<StubFusionDecision>())
    , m_plc(std::make_unique<StubPlcGateway>())
    , m_store(std::make_unique<StubResultStore>())
    , m_recipe(std::make_unique<StubRecipeProvider>())
{
    m_pipeline = std::make_unique<InspectionPipeline>(*m_algorithm, *m_decision, *m_plc, *m_store);

    const QStringList sampleDirs = {
        QStringLiteral("data/samples"),
        QStringLiteral("../data/samples"),
        QStringLiteral("../../data/samples"),
    };
    for (const QString& sampleDir : sampleDirs) {
        if (QDir(sampleDir).exists()) {
            m_lastDir = QDir(sampleDir).absolutePath();
            break;
        }
    }

    setWindowTitle(QStringLiteral("7号电池壳视觉检测"));
    resize(1360, 860);
    setMinimumSize(1100, 700);
    buildUi();
    appendLog(QStringLiteral("就绪"),
              QStringLiteral("桌面框架已启动。采集、算法、PLC、追溯均为桩，结果标注「演示占位」。"));
    appendLog(QStringLiteral("就绪"),
              QStringLiteral("相位一判决只有 OK/NG，不做缺陷分级。超时或未检不会按合格放行。"));
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    auto* root = new QFrame(this);
    root->setObjectName(QStringLiteral("root"));
    root->setFrameShape(QFrame::NoFrame);
    auto* outer = new QVBoxLayout(root);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto* topBar = new QFrame(root);
    topBar->setObjectName(QStringLiteral("topBar"));
    topBar->setFrameShape(QFrame::NoFrame);
    topBar->setFixedHeight(64);
    auto* topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(16, 8, 16, 8);
    topLayout->setSpacing(12);

    auto* mark = new QLabel(topBar);
    mark->setObjectName(QStringLiteral("titleMark"));
    mark->setFixedSize(8, 32);

    auto* titleBox = new QVBoxLayout;
    titleBox->setSpacing(0);
    auto* title = new QLabel(QStringLiteral("7号电池壳视觉检测"), topBar);
    title->setObjectName(QStringLiteral("appTitle"));
    auto* subtitle = new QLabel(QStringLiteral("桌面框架  ·  相位一仅 OK/NG  ·  算法 / 相机 / PLC 为桩"), topBar);
    subtitle->setObjectName(QStringLiteral("appSubtitle"));
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);

    m_chipAcq = makeChip(QStringLiteral("采集  文件桩"), topBar);
    m_chipAlgo = makeChip(QStringLiteral("算法  未运行"), topBar);
    m_chipDecision = makeChip(QStringLiteral("判决  待检测"), topBar);
    m_chipPlc = makeChip(QStringLiteral("PLC  未连接"), topBar);
    m_chipTrace = makeChip(QStringLiteral("追溯  0 条"), topBar);

    topLayout->addWidget(mark);
    topLayout->addLayout(titleBox);
    topLayout->addStretch(1);
    topLayout->addWidget(m_chipAcq);
    topLayout->addWidget(m_chipAlgo);
    topLayout->addWidget(m_chipDecision);
    topLayout->addWidget(m_chipPlc);
    topLayout->addWidget(m_chipTrace);

    auto* commandBar = new QFrame(root);
    commandBar->setObjectName(QStringLiteral("commandBar"));
    commandBar->setFrameShape(QFrame::NoFrame);
    commandBar->setFixedHeight(52);
    auto* commandLayout = new QHBoxLayout(commandBar);
    commandLayout->setContentsMargins(12, 8, 12, 8);
    commandLayout->setSpacing(8);

    auto* openButton = new QPushButton(QStringLiteral("打开图像"), commandBar);
    openButton->setObjectName(QStringLiteral("openButton"));
    openButton->setToolTip(QStringLiteral("从本地文件载入侧面或口部图像。不连接相机。"));
    m_runButton = new QPushButton(QStringLiteral("运行检测"), commandBar);
    m_runButton->setObjectName(QStringLiteral("runButton"));
    m_runButton->setToolTip(QStringLiteral("调用桩流水线：四路算法槽位、融合判决、PLC 桩、追溯桩。"));
    auto* showButton = new QPushButton(QStringLiteral("显示结果"), commandBar);
    showButton->setObjectName(QStringLiteral("showResultButton"));
    showButton->setToolTip(QStringLiteral("把最近一次 OK/NG 写入底部日志。"));
    m_timeoutButton = new QPushButton(QStringLiteral("模拟超时"), commandBar);
    m_timeoutButton->setObjectName(QStringLiteral("timeoutButton"));
    m_timeoutButton->setToolTip(QStringLiteral("演示超时联锁：超时不得判为 OK。"));

    auto* targetLabel = new QLabel(QStringLiteral("载入到"), commandBar);
    targetLabel->setObjectName(QStringLiteral("commandHint"));
    m_targetCombo = new QComboBox(commandBar);
    m_targetCombo->setObjectName(QStringLiteral("loadTarget"));
    m_targetCombo->addItem(QStringLiteral("自动（按文件名）"));
    m_targetCombo->addItem(QStringLiteral("侧面"));
    m_targetCombo->addItem(QStringLiteral("口部"));
    m_targetCombo->setMinimumWidth(160);

    auto* stationHint = new QLabel(QStringLiteral("工位  桌面框架    料号  —    相位一输出 OK/NG，无缺陷等级"), commandBar);
    stationHint->setObjectName(QStringLiteral("commandHint"));

    commandLayout->addWidget(openButton);
    commandLayout->addWidget(m_runButton);
    commandLayout->addWidget(showButton);
    commandLayout->addWidget(m_timeoutButton);
    commandLayout->addSpacing(12);
    commandLayout->addWidget(targetLabel);
    commandLayout->addWidget(m_targetCombo);
    commandLayout->addStretch(1);
    commandLayout->addWidget(stationHint);

    auto* verticalSplit = new QSplitter(Qt::Vertical, root);
    verticalSplit->setObjectName(QStringLiteral("mainSplitter"));
    verticalSplit->setChildrenCollapsible(false);
    verticalSplit->setHandleWidth(6);

    auto* horizontalSplit = new QSplitter(Qt::Horizontal, verticalSplit);
    horizontalSplit->setChildrenCollapsible(false);
    horizontalSplit->setHandleWidth(6);

    auto* imageSplit = new QSplitter(Qt::Horizontal, horizontalSplit);
    imageSplit->setChildrenCollapsible(false);
    imageSplit->setHandleWidth(6);
    m_sidePane = new ImagePane(QStringLiteral("侧面  ·  外圆"), QStringLiteral("未加载侧面图像"), imageSplit);
    m_sidePane->setObjectName(QStringLiteral("sidePane"));
    m_mouthPane = new ImagePane(QStringLiteral("口部  ·  拉横 / 毛边"), QStringLiteral("未加载口部图像"), imageSplit);
    m_mouthPane->setObjectName(QStringLiteral("mouthPane"));
    imageSplit->addWidget(m_sidePane);
    imageSplit->addWidget(m_mouthPane);
    imageSplit->setStretchFactor(0, 1);
    imageSplit->setStretchFactor(1, 1);

    auto* resultFrame = new QFrame(horizontalSplit);
    resultFrame->setObjectName(QStringLiteral("resultFrame"));
    resultFrame->setFrameShape(QFrame::NoFrame);
    resultFrame->setMinimumWidth(380);
    resultFrame->setMaximumWidth(440);
    auto* resultLayout = new QVBoxLayout(resultFrame);
    resultLayout->setContentsMargins(12, 10, 12, 10);
    resultLayout->setSpacing(6);

    auto* resultInner = resultFrame;

    auto* panelTitle = new QLabel(QStringLiteral("检测结果"), resultInner);
    panelTitle->setObjectName(QStringLiteral("panelTitle"));

    m_verdictLamp = new QFrame(resultInner);
    m_verdictLamp->setObjectName(QStringLiteral("verdictLamp"));
    m_verdictLamp->setProperty("verdict", QStringLiteral("idle"));
    m_verdictLamp->setMinimumHeight(84);
    m_verdictLamp->setMaximumHeight(96);
    auto* lampLayout = new QVBoxLayout(m_verdictLamp);
    lampLayout->setContentsMargins(8, 6, 8, 6);
    lampLayout->setSpacing(0);
    m_verdictText = new QLabel(QStringLiteral("—"), m_verdictLamp);
    m_verdictText->setObjectName(QStringLiteral("verdictText"));
    m_verdictText->setAlignment(Qt::AlignCenter);
    m_verdictSub = new QLabel(QStringLiteral("待检测"), m_verdictLamp);
    m_verdictSub->setObjectName(QStringLiteral("verdictSub"));
    m_verdictSub->setAlignment(Qt::AlignCenter);
    lampLayout->addWidget(m_verdictText);
    lampLayout->addWidget(m_verdictSub);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(6);
    grid->setColumnStretch(1, 1);
    m_workpieceValue = addField(grid, 0, QStringLiteral("工件"));
    m_timeValue = addField(grid, 1, QStringLiteral("时间"));
    m_recipeValue = addField(grid, 2, QStringLiteral("配方"));
    m_recipeValue->setText(QStringLiteral("未加载"));
    m_plcValue = addField(grid, 3, QStringLiteral("PLC"));
    m_plcValue->setText(QStringLiteral("未连接"));
    m_defectValue = addField(grid, 4, QStringLiteral("缺陷类别"));
    m_defectValue->setObjectName(QStringLiteral("defectClassValue"));
    m_lengthValue = addField(grid, 5, QStringLiteral("长度"));
    m_lengthValue->setObjectName(QStringLiteral("lengthValue"));

    m_placeholderNote = new QLabel(
        QStringLiteral("尚未检测。运行后的 OK/NG、缺陷类别和长度都是演示占位，不能当作产线结果。"),
        resultInner);
    m_placeholderNote->setObjectName(QStringLiteral("placeholderNote"));
    m_placeholderNote->setWordWrap(true);
    m_placeholderNote->setTextInteractionFlags(Qt::TextSelectableByMouse);

    auto* branchTitle = new QLabel(QStringLiteral("四路分支"), resultInner);
    branchTitle->setObjectName(QStringLiteral("panelTitle"));

    m_branchTable = new QTableWidget(4, 3, resultInner);
    m_branchTable->setObjectName(QStringLiteral("branchTable"));
    m_branchTable->setHorizontalHeaderLabels(
        {QStringLiteral("分支"), QStringLiteral("状态"), QStringLiteral("说明")});
    m_branchTable->verticalHeader()->setVisible(false);
    m_branchTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_branchTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_branchTable->setFocusPolicy(Qt::NoFocus);
    m_branchTable->setWordWrap(false);
    m_branchTable->setTextElideMode(Qt::ElideRight);
    m_branchTable->setShowGrid(true);
    m_branchTable->horizontalHeader()->setStretchLastSection(true);
    m_branchTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_branchTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_branchTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_branchTable->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    m_branchTable->verticalHeader()->setDefaultSectionSize(26);
    m_branchTable->setFixedHeight(26 * 4 + 30);
    setBranchRow(0, QStringLiteral("A1 砂眼/孔洞"), QStringLiteral("未运行"), QStringLiteral("—"));
    setBranchRow(1, QStringLiteral("A2 外圆划伤/磕碰"), QStringLiteral("未运行"), QStringLiteral("—"));
    setBranchRow(2, QStringLiteral("A2 口部拉横/毛边"), QStringLiteral("未运行"), QStringLiteral("—"));
    setBranchRow(3, QStringLiteral("A3 长度测量"), QStringLiteral("未运行"), QStringLiteral("—"));

    resultLayout->addWidget(panelTitle);
    resultLayout->addWidget(m_verdictLamp);
    resultLayout->addLayout(grid);
    resultLayout->addWidget(m_placeholderNote);
    resultLayout->addWidget(branchTitle);
    resultLayout->addWidget(m_branchTable);
    resultLayout->addStretch(1);

    horizontalSplit->addWidget(imageSplit);
    horizontalSplit->addWidget(resultFrame);
    horizontalSplit->setStretchFactor(0, 1);
    horizontalSplit->setStretchFactor(1, 0);
    horizontalSplit->setSizes({940, 420});

    auto* logFrame = new QFrame(verticalSplit);
    logFrame->setObjectName(QStringLiteral("logFrame"));
    logFrame->setFrameShape(QFrame::NoFrame);
    logFrame->setMinimumHeight(120);
    auto* logLayout = new QVBoxLayout(logFrame);
    logLayout->setContentsMargins(0, 0, 0, 0);
    logLayout->setSpacing(0);
    auto* logTitle = new QLabel(QStringLiteral("运行日志"), logFrame);
    logTitle->setObjectName(QStringLiteral("logTitle"));
    m_log = new QPlainTextEdit(logFrame);
    m_log->setObjectName(QStringLiteral("logView"));
    m_log->setReadOnly(true);
    m_log->setUndoRedoEnabled(false);
    m_log->setMaximumBlockCount(500);
    logLayout->addWidget(logTitle);
    logLayout->addWidget(m_log, 1);

    verticalSplit->addWidget(horizontalSplit);
    verticalSplit->addWidget(logFrame);
    verticalSplit->setStretchFactor(0, 1);
    verticalSplit->setStretchFactor(1, 0);
    verticalSplit->setSizes({640, 150});

    outer->addWidget(topBar);
    outer->addWidget(commandBar);
    outer->addWidget(verticalSplit, 1);
    setCentralWidget(root);

    connect(openButton, &QPushButton::clicked, this, &MainWindow::openImage);
    connect(m_runButton, &QPushButton::clicked, this, &MainWindow::runInspection);
    connect(showButton, &QPushButton::clicked, this, &MainWindow::showLastResult);
    connect(m_timeoutButton, &QPushButton::clicked, this, &MainWindow::simulateTimeout);
    refreshActionState();
}

bool MainWindow::loadImageFile(const QString& path, ViewKind preferred, QString& error)
{
    Frame frame;
    if (!m_acquisition->loadFile(path, frame, error)) {
        return false;
    }

    ViewKind view = preferred;
    if (view == ViewKind::Unknown) {
        view = frame.view;
    }
    if (view == ViewKind::Unknown) {
        view = m_side.isEmpty() ? ViewKind::Side : ViewKind::Mouth;
    }
    frame.view = view;

    const QFileInfo info(path);
    const QString caption = QStringLiteral("%1    %2×%3")
                                .arg(info.fileName())
                                .arg(frame.image.width())
                                .arg(frame.image.height());
    if (view == ViewKind::Mouth) {
        m_mouth = frame;
        m_mouthPane->setImage(frame.image, caption);
        appendLog(QStringLiteral("采集"), QStringLiteral("口部图像已载入：%1").arg(info.fileName()));
    } else {
        m_side = frame;
        m_sidePane->setImage(frame.image, caption);
        appendLog(QStringLiteral("采集"), QStringLiteral("侧面图像已载入：%1").arg(info.fileName()));
    }

    m_chipAcq->setText(QStringLiteral("采集  已加载文件"));
    refreshActionState();
    error.clear();
    return true;
}

void MainWindow::openImage()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        QStringLiteral("打开图像"),
        m_lastDir,
        QStringLiteral("图像 (*.png *.jpg *.jpeg *.bmp *.tif *.tiff);;所有文件 (*)"));
    if (path.isEmpty()) {
        return;
    }
    m_lastDir = QFileInfo(path).absolutePath();

    ViewKind preferred = ViewKind::Unknown;
    if (m_targetCombo->currentIndex() == 1) {
        preferred = ViewKind::Side;
    } else if (m_targetCombo->currentIndex() == 2) {
        preferred = ViewKind::Mouth;
    }

    QString error;
    if (!loadImageFile(path, preferred, error)) {
        appendLog(QStringLiteral("错误"), error);
        QMessageBox::warning(this, QStringLiteral("无法打开图像"), error);
    }
}

void MainWindow::runInspection()
{
    runJob(false);
}

void MainWindow::simulateTimeout()
{
    runJob(true);
}

void MainWindow::runJob(bool forceTimeout)
{
    if (m_side.isEmpty() && m_mouth.isEmpty()) {
        appendLog(QStringLiteral("错误"), QStringLiteral("未加载图像，拒绝检测。"));
        return;
    }

    InspectionJob job;
    job.frames.side = m_side;
    job.frames.mouth = m_mouth;
    job.frames.workpieceId = workpieceIdNow();
    job.recipe = m_recipe->current();
    job.timeoutMs = 30000;
    job.forceTimeout = forceTimeout;
    m_lastReport = m_pipeline->run(job);
    m_hasReport = true;
    presentReport(m_lastReport);
}

void MainWindow::showLastResult()
{
    if (!m_hasReport) {
        appendLog(QStringLiteral("结果"), QStringLiteral("尚无检测结果。请先打开图像并运行检测。"));
        return;
    }
    const Decision& decision = m_lastReport.decision;
    appendLog(QStringLiteral("结果"),
              QStringLiteral("工件 %1    判决 %2    缺陷类别 %3    长度 %4    %5")
                  .arg(m_lastReport.workpieceId,
                       verdictText(decision.verdict),
                       decision.defectClassText,
                       decision.lengthText,
                       decision.note));
}

void MainWindow::presentReport(const InspectionReport& report)
{
    const Decision& decision = report.decision;
    const QString property = decision.verdict == Verdict::Ok ? QStringLiteral("ok") : QStringLiteral("ng");
    const QString subtitle = decision.timedOut
                                 ? QStringLiteral("演示占位 · 超时，禁止默认 OK")
                                 : QStringLiteral("演示占位 · 未检不放行");
    applyVerdict(verdictText(decision.verdict), subtitle, property);

    m_workpieceValue->setText(report.workpieceId);
    m_timeValue->setText(report.timestampText);
    m_recipeValue->setText(QStringLiteral("未加载"));
    m_plcValue->setText(decision.timedOut ? QStringLiteral("未连接 · 超时拟写 NG")
                                          : QStringLiteral("未连接 · 拟写 %1").arg(verdictText(decision.verdict)));
    m_defectValue->setText(decision.defectClassText);
    m_lengthValue->setText(decision.lengthText);
    m_placeholderNote->setText(decision.note);

    if (report.branches.size() == 4) {
        for (int row = 0; row < report.branches.size(); ++row) {
            const BranchResult& branch = report.branches.at(row);
            QString status = QStringLiteral("演示占位");
            if (branch.timedOut) {
                status = QStringLiteral("超时");
            } else if (branch.inputMissing) {
                status = QStringLiteral("缺图");
            }
            setBranchRow(row, branch.name, status, branch.summary);
        }
    }

    m_chipAlgo->setText(QStringLiteral("算法  演示占位"));
    m_chipDecision->setText(decision.timedOut ? QStringLiteral("判决  超时/NG")
                                              : QStringLiteral("判决  %1").arg(verdictText(decision.verdict)));
    m_chipPlc->setText(QStringLiteral("PLC  未连接"));
    m_chipTrace->setText(QStringLiteral("追溯  %1 条").arg(report.traceCount));

    for (const QString& line : report.logs) {
        appendLog(QStringLiteral("流程"), line);
    }
}

void MainWindow::appendLog(const QString& level, const QString& message)
{
    const QString line = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"))
                         + QStringLiteral("    ") + level + QStringLiteral("    ") + message;
    m_log->appendPlainText(line);
}

void MainWindow::applyVerdict(const QString& code, const QString& subtitle, const QString& property)
{
    m_verdictText->setText(code);
    m_verdictSub->setText(subtitle);
    m_verdictLamp->setProperty("verdict", property);
    m_verdictLamp->style()->unpolish(m_verdictLamp);
    m_verdictLamp->style()->polish(m_verdictLamp);
    m_verdictLamp->update();
}

void MainWindow::setBranchRow(int row, const QString& name, const QString& status, const QString& summary)
{
    const QString columns[3] = {name, status, summary};
    for (int column = 0; column < 3; ++column) {
        auto* item = m_branchTable->item(row, column);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            item->setFlags(Qt::ItemIsEnabled);
            m_branchTable->setItem(row, column, item);
        }
        item->setText(columns[column]);
        item->setToolTip(columns[column]);
    }
}

void MainWindow::refreshActionState()
{
    const bool ready = !m_side.isEmpty() || !m_mouth.isEmpty();
    m_runButton->setEnabled(ready);
    m_timeoutButton->setEnabled(ready);
}

} // namespace bsv
