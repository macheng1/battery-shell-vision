#pragma once

#include "acquisition/FileImageAcquisition.h"
#include "algorithm/StubAlgorithmService.h"
#include "core/Types.h"
#include "decision/StubFusionDecision.h"
#include "pipeline/InspectionPipeline.h"
#include "plc/StubPlcGateway.h"
#include "recipe/StubRecipeProvider.h"
#include "trace/StubResultStore.h"

#include <QFrame>
#include <QMainWindow>

#include <memory>

class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

namespace bsv {

class ImagePane;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

    bool loadImageFile(const QString& path, ViewKind preferred, QString& error);
    void runInspection();
    void showLastResult();
    void simulateTimeout();

private:
    void buildUi();
    void openImage();
    void runJob(bool forceTimeout);
    void presentReport(const InspectionReport& report);
    void appendLog(const QString& level, const QString& message);
    void applyVerdict(const QString& code, const QString& subtitle, const QString& property);
    void setBranchRow(int row, const QString& name, const QString& status, const QString& summary);
    void refreshActionState();

    std::unique_ptr<FileImageAcquisition> m_acquisition;
    std::unique_ptr<StubAlgorithmService> m_algorithm;
    std::unique_ptr<StubFusionDecision> m_decision;
    std::unique_ptr<StubPlcGateway> m_plc;
    std::unique_ptr<StubResultStore> m_store;
    std::unique_ptr<StubRecipeProvider> m_recipe;
    std::unique_ptr<InspectionPipeline> m_pipeline;

    Frame m_side;
    Frame m_mouth;
    bool m_hasReport = false;
    InspectionReport m_lastReport;
    QString m_lastDir;

    QLabel* m_chipAcq = nullptr;
    QLabel* m_chipAlgo = nullptr;
    QLabel* m_chipDecision = nullptr;
    QLabel* m_chipPlc = nullptr;
    QLabel* m_chipTrace = nullptr;
    QComboBox* m_targetCombo = nullptr;
    QPushButton* m_runButton = nullptr;
    QPushButton* m_timeoutButton = nullptr;
    ImagePane* m_sidePane = nullptr;
    ImagePane* m_mouthPane = nullptr;
    QFrame* m_verdictLamp = nullptr;
    QLabel* m_verdictText = nullptr;
    QLabel* m_verdictSub = nullptr;
    QLabel* m_workpieceValue = nullptr;
    QLabel* m_timeValue = nullptr;
    QLabel* m_recipeValue = nullptr;
    QLabel* m_plcValue = nullptr;
    QLabel* m_defectValue = nullptr;
    QLabel* m_lengthValue = nullptr;
    QLabel* m_placeholderNote = nullptr;
    QTableWidget* m_branchTable = nullptr;
    QPlainTextEdit* m_log = nullptr;
};

} // namespace bsv
