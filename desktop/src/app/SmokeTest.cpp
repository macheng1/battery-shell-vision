#include "app/SmokeTest.h"

#include "acquisition/FileImageAcquisition.h"
#include "algorithm/StubAlgorithmService.h"
#include "app/MainWindow.h"
#include "decision/IFusionDecision.h"
#include "pipeline/InspectionPipeline.h"
#include "plc/StubPlcGateway.h"
#include "trace/StubResultStore.h"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QLabel>
#include <QPlainTextEdit>
#include <QTableWidget>

#include <cstdio>

namespace bsv {
namespace {

class Check {
public:
    explicit Check(int& failures)
        : m_failures(failures)
    {
    }

    void expect(bool ok, const char* message)
    {
        if (ok) {
            std::fprintf(stderr, "smoke: PASS  %s\n", message);
            return;
        }
        std::fprintf(stderr, "smoke: FAIL  %s\n", message);
        ++m_failures;
    }

private:
    int& m_failures;
};

class OkDecision final : public IFusionDecision {
public:
    Decision fuse(const QList<BranchResult>&, bool timedOut, const RecipeSnapshot&) const override
    {
        Decision decision;
        decision.verdict = Verdict::Ok;
        decision.placeholder = false;
        decision.timedOut = timedOut;
        decision.defectClassText = QStringLiteral("未分级（演示占位）");
        decision.lengthText = QStringLiteral("—（演示占位）");
        decision.note = QStringLiteral("测试用错误判决");
        return decision;
    }
};

class PlaceholderOkDecision final : public IFusionDecision {
public:
    Decision fuse(const QList<BranchResult>&, bool timedOut, const RecipeSnapshot&) const override
    {
        Decision decision;
        decision.verdict = Verdict::Ok;
        decision.placeholder = true;
        decision.timedOut = timedOut;
        decision.defectClassText = QStringLiteral("未分级（演示占位）");
        decision.lengthText = QStringLiteral("—（演示占位）");
        decision.note = QStringLiteral("测试用占位合格");
        return decision;
    }
};

Frame solidFrame(const QString& path, const QColor& color)
{
    QImage image(96, 64, QImage::Format_RGB32);
    image.fill(color);
    image.save(path);
    FileImageAcquisition acquisition;
    Frame frame;
    QString error;
    acquisition.loadFile(path, frame, error);
    return frame;
}

InspectionJob readyJob(const Frame& side, const Frame& mouth)
{
    InspectionJob job;
    job.frames.side = side;
    job.frames.mouth = mouth;
    job.frames.workpieceId = QStringLiteral("WP-SMOKE");
    job.recipe.loaded = false;
    job.timeoutMs = 30000;
    return job;
}

} // namespace

int runSmoke(QApplication& application)
{
    int failures = 0;
    Check check(failures);

    const QString tempDir = QDir::tempPath();
    const Frame side = solidFrame(QDir(tempDir).filePath(QStringLiteral("bsv-smoke-side.png")), QColor(48, 72, 88));
    const Frame mouth = solidFrame(QDir(tempDir).filePath(QStringLiteral("bsv-smoke-mouth.png")), QColor(88, 64, 48));
    check.expect(!side.isEmpty() && !mouth.isEmpty(), "file acquisition loads a local image");

    FileImageAcquisition acquisition;
    check.expect(acquisition.inferView(QStringLiteral("sample_side.jpg")) == ViewKind::Side, "side filename");
    check.expect(acquisition.inferView(QStringLiteral("sample_mouth.jpg")) == ViewKind::Mouth, "mouth filename");
    check.expect(acquisition.inferView(QStringLiteral("口部_01.png")) == ViewKind::Mouth, "chinese mouth filename");

    StubAlgorithmService algorithm;
    StubFusionDecision decision;
    StubPlcGateway plc;
    StubResultStore store;
    InspectionPipeline pipeline(algorithm, decision, plc, store);

    InspectionJob job = readyJob(side, mouth);
    const InspectionReport normal = pipeline.run(job);
    check.expect(normal.decision.placeholder, "stub result is placeholder");
    check.expect(normal.decision.verdict == Verdict::Ng, "uninspected stub is NG");
    check.expect(!normal.decision.timedOut, "normal path is not a timeout");
    check.expect(normal.decision.defectClassText.contains(QStringLiteral("演示占位")), "defect class placeholder");
    check.expect(normal.decision.defectClassText.contains(QStringLiteral("未分级")), "no defect grade");
    check.expect(normal.decision.lengthText.contains(QStringLiteral("演示占位")), "length placeholder");
    check.expect(normal.decision.note.contains(QStringLiteral("演示占位")), "note says placeholder");
    check.expect(normal.branches.size() == 4, "four branches");
    if (normal.branches.size() == 4) {
        check.expect(normal.branches.at(0).name == QStringLiteral("A1 砂眼/孔洞"), "branch A1 name");
        check.expect(normal.branches.at(1).name == QStringLiteral("A2 外圆划伤/磕碰"), "branch A2 side name");
        check.expect(normal.branches.at(2).name == QStringLiteral("A2 口部拉横/毛边"), "branch A2 mouth name");
        check.expect(normal.branches.at(3).name == QStringLiteral("A3 长度测量"), "branch A3 name");
    }
    check.expect(normal.plc.verdict == Verdict::Ng, "plc stub writes NG");
    check.expect(!normal.plc.connected, "plc is not connected");
    check.expect(normal.traced, "trace stub stores the record");

    job.forceTimeout = true;
    const InspectionReport timed = pipeline.run(job);
    check.expect(timed.decision.timedOut, "timeout flag");
    check.expect(timed.decision.verdict != Verdict::Ok, "timeout is not OK");
    check.expect(timed.decision.verdict == Verdict::Ng, "timeout verdict is NG");
    check.expect(timed.plc.verdict != Verdict::Ok, "plc does not publish OK on timeout");
    check.expect(timed.decision.note.contains(QStringLiteral("禁止默认 OK")), "timeout note");

    Decision forged;
    forged.verdict = Verdict::Ok;
    forged.timedOut = true;
    forged.placeholder = true;
    const PlcPublishResult rejected = plc.publish(forged);
    check.expect(rejected.verdict == Verdict::Ng, "plc gateway rejects a timeout OK");

    OkDecision badDecision;
    StubPlcGateway badPlc;
    StubResultStore badStore;
    InspectionPipeline guard(algorithm, badDecision, badPlc, badStore);
    InspectionJob loaded = readyJob(side, mouth);
    loaded.recipe.loaded = true;
    loaded.recipe.id = QStringLiteral("DEMO");
    loaded.forceTimeout = true;
    const InspectionReport corrected = guard.run(loaded);
    check.expect(corrected.decision.interlockCorrected, "pipeline corrects timeout OK");
    check.expect(corrected.decision.verdict == Verdict::Ng, "corrected verdict is NG");
    check.expect(corrected.plc.verdict == Verdict::Ng, "corrected plc write is NG");

    PlaceholderOkDecision placeholderOk;
    StubPlcGateway placeholderPlc;
    StubResultStore placeholderStore;
    InspectionPipeline placeholderGuard(algorithm, placeholderOk, placeholderPlc, placeholderStore);
    InspectionJob placeholderJob = readyJob(side, mouth);
    placeholderJob.recipe.loaded = true;
    const InspectionReport placeholderCorrected = placeholderGuard.run(placeholderJob);
    check.expect(placeholderCorrected.decision.verdict == Verdict::Ng, "placeholder cannot pass");
    check.expect(placeholderCorrected.decision.interlockCorrected, "placeholder OK is corrected");

    MainWindow window;
    window.resize(1360, 860);
    window.show();
    application.processEvents();
    check.expect(window.windowTitle().contains(QStringLiteral("7号电池壳视觉检测")), "window title");
    check.expect(window.findChild<QLabel*>(QStringLiteral("appTitle")) != nullptr, "title label");
    check.expect(window.findChild<QLabel*>(QStringLiteral("appTitle"))->text() == QStringLiteral("7号电池壳视觉检测"),
                 "title text");

    QString error;
    check.expect(window.loadImageFile(side.sourcePath, ViewKind::Side, error), "window loads side");
    check.expect(window.loadImageFile(mouth.sourcePath, ViewKind::Mouth, error), "window loads mouth");
    window.runInspection();
    application.processEvents();

    auto* lamp = window.findChild<QLabel*>(QStringLiteral("verdictText"));
    auto* lampFrame = window.findChild<QFrame*>(QStringLiteral("verdictLamp"));
    auto* note = window.findChild<QLabel*>(QStringLiteral("placeholderNote"));
    auto* defect = window.findChild<QLabel*>(QStringLiteral("defectClassValue"));
    auto* length = window.findChild<QLabel*>(QStringLiteral("lengthValue"));
    auto* log = window.findChild<QPlainTextEdit*>(QStringLiteral("logView"));
    auto* table = window.findChild<QTableWidget*>(QStringLiteral("branchTable"));
    check.expect(lamp != nullptr && lamp->text() == QStringLiteral("NG"), "lamp shows NG");
    check.expect(lampFrame != nullptr && lampFrame->property("verdict").toString() == QStringLiteral("ng"),
                 "lamp property ng");
    check.expect(note != nullptr && note->text().contains(QStringLiteral("演示占位")), "panel note");
    check.expect(defect != nullptr && defect->text().contains(QStringLiteral("未分级")), "panel defect placeholder");
    check.expect(length != nullptr && length->text().contains(QStringLiteral("演示占位")), "panel length placeholder");
    check.expect(log != nullptr && log->toPlainText().contains(QStringLiteral("演示占位")), "log mentions placeholder");
    check.expect(table != nullptr && table->rowCount() == 4, "branch table rows");
    if (table != nullptr && table->item(2, 0) != nullptr) {
        check.expect(table->item(2, 0)->text() == QStringLiteral("A2 口部拉横/毛边"), "table mouth branch");
    } else {
        check.expect(false, "table mouth branch");
    }

    window.showLastResult();
    check.expect(log->toPlainText().contains(QStringLiteral("判决 NG")), "show result writes the log");

    window.simulateTimeout();
    application.processEvents();
    check.expect(lamp->text() == QStringLiteral("NG"), "timeout lamp stays NG");
    check.expect(lampFrame->property("verdict").toString() != QStringLiteral("ok"), "timeout lamp is not ok");
    auto* sub = window.findChild<QLabel*>(QStringLiteral("verdictSub"));
    check.expect(sub != nullptr && sub->text().contains(QStringLiteral("禁止默认 OK")), "timeout subtitle");
    check.expect(log->toPlainText().contains(QStringLiteral("禁止默认 OK")), "timeout log");

    const QStringList sideSamples = {
        QStringLiteral("data/samples/sample_side.jpg"),
        QStringLiteral("../data/samples/sample_side.jpg"),
        QStringLiteral("../../data/samples/sample_side.jpg"),
    };
    const QStringList mouthSamples = {
        QStringLiteral("data/samples/sample_mouth.jpg"),
        QStringLiteral("../data/samples/sample_mouth.jpg"),
        QStringLiteral("../../data/samples/sample_mouth.jpg"),
    };
    QString sideSample;
    QString mouthSample;
    for (const QString& path : sideSamples) {
        if (QFileInfo::exists(path)) {
            sideSample = path;
            break;
        }
    }
    for (const QString& path : mouthSamples) {
        if (QFileInfo::exists(path)) {
            mouthSample = path;
            break;
        }
    }
    if (!sideSample.isEmpty() && !mouthSample.isEmpty()) {
        check.expect(window.loadImageFile(sideSample, ViewKind::Side, error), "window loads repo side sample");
        check.expect(window.loadImageFile(mouthSample, ViewKind::Mouth, error), "window loads repo mouth sample");
        window.runInspection();
        application.processEvents();
    }
    window.grab().save(QStringLiteral("/tmp/bsv-hmi-result.png"));
    std::fprintf(stderr, "smoke: saved /tmp/bsv-hmi-result.png\n");

    const QStringList sampleNames = {
        QStringLiteral("data/samples/sample_side.jpg"),
        QStringLiteral("../data/samples/sample_side.jpg"),
        QStringLiteral("../../data/samples/sample_side.jpg"),
    };
    for (const QString& sample : sampleNames) {
        if (!QFileInfo::exists(sample)) {
            continue;
        }
        check.expect(acquisition.inferView(sample) == ViewKind::Side, "repo side sample view");
        break;
    }

    Q_UNUSED(application);
    if (failures == 0) {
        std::fprintf(stderr, "smoke: all checks passed\n");
        return 0;
    }
    std::fprintf(stderr, "smoke: %d checks failed\n", failures);
    return 1;
}

} // namespace bsv
