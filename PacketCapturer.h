#ifndef PACKETCAPTURER_H
#define PACKETCAPTURER_H

#include <QObject>
#include <QThread>
#include <QTimer>
#include <QMutex>
#include <QQueue>
#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QMutexLocker>
#include <memory>

// PcapPlusPlus 头文件
#include "pcapplusplus/PcapLiveDeviceList.h"
#include "pcapplusplus/PcapLiveDevice.h"
#include "pcapplusplus/Packet.h"
#include "pcapplusplus/IPv4Layer.h"
#include "pcapplusplus/TcpLayer.h"
#include "pcapplusplus/PcapFilter.h"

// 自定义的ProtobufDecoder
#include "ProtobufDecoder.h"

// 简化的TCP缓存类 - 模仿JavaScript版本
class SimpleTcpCache {
public:
    void addPacket(quint32 seq, const QByteArray& data);
    QByteArray takePacket(quint32 seq);
    bool hasPacket(quint32 seq) const;
    void clear();
    int size() const;

private:
    void cleanExpiredEntries();

    QMap<quint32, QByteArray> cache;
    int cacheSize = 0;
    qint64 lastCleanTime = 0;
    mutable QMutex mutex;
};

// 简化的工作线程类 - 移除复杂的多线程逻辑
class PacketCaptureWorker : public QObject {
    Q_OBJECT

public:
    explicit PacketCaptureWorker(QObject* parent = nullptr);
    ~PacketCaptureWorker();

    bool initializeCapture(const QString& deviceName);

public slots:
    void startCapture();
    void stopCapture();

signals:
    void serverDetected(const QString& serverInfo);
    void playerUidDetected(quint64 uid);
    void damageEvent(quint64 operatorUid, quint32 skill, quint64 damage,
                     quint64 hpLessen, bool isCrit, bool isLucky);
    void errorOccurred(const QString& error);
    void logMessage(const QString& message, const QString& level = "info");

private slots:
    void onPacketReceived(pcpp::RawPacket* packet, pcpp::PcapLiveDevice* dev, void* cookie);

private:
    // 简化的数据处理方法
    void processTcpPacket(const pcpp::TcpLayer* tcpLayer, const pcpp::IPv4Layer* ipv4Layer);
    bool identifyGameServer(const QByteArray& data, const QString& srcServer);
    void processPacket(QByteArray& buffer);
    void processGameData(const QByteArray& data);

    // 专门的消息处理方法
    void handlePlayerUidMessage(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& message);

    // Protobuf相关方法
    std::shared_ptr<ProtobufDecoder::ProtoMessage> parseProtobuf(const QByteArray& data);
    void processDamageData(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& message, quint64 operatorUid);
    void parseSingleDamageEvent(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& damageMessage, quint64 defaultOperatorUid);

    // 辅助方法
    void clearTcpCache();

    // 成员变量
    pcpp::PcapLiveDevice* device;
    QString currentServer;
    quint64 userUid;

    // 简化的TCP重组变量 - 模仿JavaScript版本
    SimpleTcpCache tcpCache;
    QByteArray tcpDataBuffer;  // 对应JS版本的_data
    quint32 tcpNextSeq;        // 对应JS版本的tcp_next_seq，初始值为0（对应JS的-1）
    qint64 tcpLastTime;        // 对应JS版本的tcp_last_time
    bool isFirstPacket;        // 标记是否为第一个包

    // 状态变量
    bool captureRunning;
};

// 统计数据结构 - 保持不变
struct DamageStats {
    quint64 normal = 0;
    quint64 critical = 0;
    quint64 lucky = 0;
    quint64 crit_lucky = 0;
    quint64 hpLessen = 0;
    quint64 total = 0;
};

struct CountStats {
    int normal = 0;
    int critical = 0;
    int lucky = 0;
    int total = 0;
};

struct RealtimeDps {
    quint64 value = 0;
    quint64 max = 0;
};

struct DpsEntry {
    qint64 time;
    quint64 damage;
};

struct UserStats {
    DamageStats totalDamage;
    CountStats totalCount;
    RealtimeDps realtimeDps;
    QQueue<DpsEntry> dpsWindow;
    QList<qint64> damageTime; // [开始时间, 结束时间]

    double getTotalDps() const {
        if (damageTime.size() == 2 && damageTime[1] > damageTime[0]) {
            double seconds = (damageTime[1] - damageTime[0]) / 1000.0;
            return totalDamage.total / seconds;
        }
        return 0.0;
    }
};

// 主要的包捕获类 - 简化线程管理
class PacketCapturer : public QObject {
    Q_OBJECT

public:
    explicit PacketCapturer(QObject* parent = nullptr);
    ~PacketCapturer();

    // 设备相关
    QStringList getAvailableDevices();
    bool startCapture(int deviceIndex);
    void stopCapture();
    bool isCapturing() const { return capturing; }

    // 数据获取
    QJsonObject getStatsData() const;
    void clearStats();

    // 状态查询
    QString getCurrentServer() const { return currentServer; }
    quint64 getCurrentUid() const { return currentUid; }

signals:
    void captureStarted();
    void captureStopped();
    void serverDetected(const QString& serverInfo);
    void playerDetected(quint64 uid);
    void statsUpdated();
    void errorOccurred(const QString& error);
    void logMessage(const QString& message, const QString& level = "info");

private slots:
    void onServerDetected(const QString& serverInfo);
    void onPlayerUidDetected(quint64 uid);
    void onDamageEvent(quint64 operatorUid, quint32 skill, quint64 damage,
                       quint64 hpLessen, bool isCrit, bool isLucky);
    void onWorkerError(const QString& error);
    void onWorkerLog(const QString& message);
    void updateRealtimeDps();

private:
    void initializeRealtimeDpsTimer();

    QThread* workerThread;
    PacketCaptureWorker* worker;

    // 设备列表
    QStringList deviceList;

    // 统计数据
    QMap<quint64, UserStats> userStats;
    mutable QMutex statsMutex;
    QTimer* dpsTimer;

    // 状态变量
    bool capturing;
    QString currentServer;
    quint64 currentUid;
};

#endif // PACKETCAPTURER_H
