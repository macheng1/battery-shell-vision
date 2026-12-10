#pragma once

#include <QImage>
#include <QList>
#include <QString>
#include <QStringList>

namespace bsv {

// 相位一判决只有 OK / NG，不设缺陷等级。
enum class Verdict {
    Ok,
    Ng
};

enum class ViewKind {
    Unknown,
    Side,
    Mouth
};

// 四路并行槽位，名称与软件方案一致。
enum class BranchId {
    A1SandHole,
    A2SideScratch,
    A2MouthEdge,
    A3Length
};

inline QString verdictText(Verdict verdict)
{
    return verdict == Verdict::Ok ? QStringLiteral("OK") : QStringLiteral("NG");
}

struct Frame {
    QString sourcePath;
    ViewKind view = ViewKind::Unknown;
    QImage image;
    qint64 timestampMs = 0;

    bool isEmpty() const
    {
        return image.isNull();
    }
};

struct FrameBundle {
    Frame side;
    Frame mouth;
    QString workpieceId;
};

struct BranchResult {
    BranchId id = BranchId::A1SandHole;
    QString name;
    bool placeholder = true;
    bool timedOut = false;
    bool inputMissing = false;
    QString summary;
};

struct Decision {
    Verdict verdict = Verdict::Ng;
    bool placeholder = true;
    bool timedOut = false;
    bool interlockCorrected = false;
    QString defectClassText;
    QString lengthText;
    QString note;
};

struct RecipeSnapshot {
    bool loaded = false;
    QString id;
    QString version;
    QString displayText;
};

struct PlcPublishResult {
    bool connected = false;
    bool alarm = false;
    Verdict verdict = Verdict::Ng;
    QString message;
};

struct TraceRecord {
    QString workpieceId;
    QString timestampIso;
    Verdict verdict = Verdict::Ng;
    bool placeholder = true;
    bool timedOut = false;
    QString defectClassText;
    QString lengthText;
    QString recipeId;
    QString note;
};

struct InspectionJob {
    FrameBundle frames;
    RecipeSnapshot recipe;
    // 桩默认放宽，避免线程启动被误判为超时。
    // 设计文档里的节拍示意是采图到结果宜 ≤150～250 ms，本框架不考核该节拍。
    int timeoutMs = 30000;
    bool forceTimeout = false;
};

struct InspectionReport {
    QString workpieceId;
    QString timestampText;
    Decision decision;
    QList<BranchResult> branches;
    PlcPublishResult plc;
    bool traced = false;
    int traceCount = 0;
    QStringList logs;
};

} // namespace bsv
