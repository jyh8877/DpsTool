#include "PacketCapturer.h"
#include <QJsonArray>
#include <QCoreApplication>
#include <QThread>
#include <QDebug>
#include <zstd.h>
// PcapPlusPlus 头文件
#include "pcapplusplus/PcapLiveDeviceList.h"
#include "pcapplusplus/PcapLiveDevice.h"
#include "pcapplusplus/Packet.h"
#include "pcapplusplus/IPv4Layer.h"
#include "pcapplusplus/TcpLayer.h"
#include "pcapplusplus/PcapFilter.h"

// 定义调试宏
#ifdef QT_DEBUG
#define DEBUG_LOG(message, level) emit logMessage(message, level)
#define VERBOSE_DEBUG 1
#else
#define DEBUG_LOG(message, level) // 空操作
#define VERBOSE_DEBUG 0
#endif

#define INFO_LOG(message) emit logMessage(message, "info")
#define WARN_LOG(message) emit logMessage(message, "warn")
#define ERROR_LOG(message) emit logMessage(message, "error")

// SimpleTcpCache Implementation - 模仿JavaScript版本的简单缓存
void SimpleTcpCache::addPacket(quint32 seq, const QByteArray& data) {
    QMutexLocker locker(&mutex);
    cache[seq] = data;
    cacheSize++;

    // 简单的清理策略 - 避免缓存过大
    if (cacheSize > 50) {
        auto now = QDateTime::currentMSecsSinceEpoch();
        if (now - lastCleanTime > 10000) { // 10秒清理一次
            cleanExpiredEntries();
            lastCleanTime = now;
        }
    }
}

QByteArray SimpleTcpCache::takePacket(quint32 seq) {
    QMutexLocker locker(&mutex);
    if (cache.contains(seq)) {
        QByteArray data = cache.take(seq);
        cacheSize--;
        return data;
    }
    return QByteArray();
}

bool SimpleTcpCache::hasPacket(quint32 seq) const {
    QMutexLocker locker(const_cast<QMutex*>(&mutex));
    return cache.contains(seq);
}

void SimpleTcpCache::clear() {
    QMutexLocker locker(&mutex);
    cache.clear();
    cacheSize = 0;
}

int SimpleTcpCache::size() const {
    QMutexLocker locker(const_cast<QMutex*>(&mutex));
    return cacheSize;
}

void SimpleTcpCache::cleanExpiredEntries() {
    // 简单策略：如果缓存过大，清理一半数据
    if (cacheSize > 100) {
        auto it = cache.begin();
        int toRemove = cacheSize / 2;
        while (it != cache.end() && toRemove > 0) {
            it = cache.erase(it);
            toRemove--;
            cacheSize--;
        }
    }
}

// PacketCaptureWorker Implementation - 大幅简化
PacketCaptureWorker::PacketCaptureWorker(QObject* parent)
    : QObject(parent)
    , device(nullptr)
    , userUid(0)
    , tcpNextSeq(0)          // 对应JS版本的tcp_next_seq = -1
    , tcpLastTime(0)
    , isFirstPacket(true)    // 标记第一个包
    , captureRunning(false)
{
    // 预分配缓冲区
    tcpDataBuffer.reserve(2 * 1024 * 1024); // 2MB，对应JS版本的_data
}

PacketCaptureWorker::~PacketCaptureWorker() {
    stopCapture();
}

bool PacketCaptureWorker::initializeCapture(const QString& deviceName) {
    INFO_LOG("开始初始化网络设备...");

    // 获取所有网络设备
    const std::vector<pcpp::PcapLiveDevice*>& devList =
        pcpp::PcapLiveDeviceList::getInstance().getPcapLiveDevicesList();

    device = nullptr;
    for (const auto& dev : devList) {
        if (QString::fromStdString(dev->getName()) == deviceName ||
            QString::fromStdString(dev->getDesc()) == deviceName) {
            device = dev;
            break;
        }
    }

    if (!device) {
        ERROR_LOG(QString("找不到设备: %1").arg(deviceName));
        return false;
    }

    if (!device->open()) {
        ERROR_LOG(QString("无法打开设备: %1").arg(deviceName));
        return false;
    }

    // 设置TCP过滤器 - 与JS版本的'ip and tcp'一致
    pcpp::ProtoFilter protocolFilter(pcpp::TCP);
    if (!device->setFilter(protocolFilter)) {
        WARN_LOG("警告: 无法设置TCP过滤器");
    }

    INFO_LOG(QString("成功初始化设备: %1").arg(deviceName));
    return true;
}

void PacketCaptureWorker::startCapture() {
    if (!device || captureRunning) {
        return;
    }

    captureRunning = true;
    INFO_LOG("尝试识别游戏服务器，请稍候...");

    // 设置包捕获回调
    device->startCapture(
        [](pcpp::RawPacket* packet, pcpp::PcapLiveDevice* dev, void* cookie) {
            static_cast<PacketCaptureWorker*>(cookie)->onPacketReceived(packet, dev, cookie);
        },
        this
        );

    INFO_LOG("开始抓包...");
}

void PacketCaptureWorker::stopCapture() {
    if (device && captureRunning) {
        device->stopCapture();
        device->close();
        captureRunning = false;
        INFO_LOG("抓包已停止");
    }
}

void PacketCaptureWorker::onPacketReceived(pcpp::RawPacket* packet,
                                           pcpp::PcapLiveDevice* dev, void* cookie) {
    Q_UNUSED(dev)
    Q_UNUSED(cookie)

    pcpp::Packet parsedPacket(packet);

    // 检查是否为IPv4 TCP包
    pcpp::IPv4Layer* ipv4Layer = parsedPacket.getLayerOfType<pcpp::IPv4Layer>();
    pcpp::TcpLayer* tcpLayer = parsedPacket.getLayerOfType<pcpp::TcpLayer>();

    if (ipv4Layer && tcpLayer) {
        processTcpPacket(tcpLayer, ipv4Layer);
    }
}

void PacketCaptureWorker::processTcpPacket(const pcpp::TcpLayer* tcpLayer,
                                           const pcpp::IPv4Layer* ipv4Layer) {
    // 获取TCP payload
    size_t payloadLen = tcpLayer->getLayerPayloadSize();
    if (payloadLen == 0) return;

    const uint8_t* payload = tcpLayer->getLayerPayload();
    QByteArray tcpData(reinterpret_cast<const char*>(payload), payloadLen);

    // 获取连接信息
    QString srcAddr = QString::fromStdString(ipv4Layer->getSrcIPAddress().toString());
    QString dstAddr = QString::fromStdString(ipv4Layer->getDstIPAddress().toString());
    uint16_t srcPort = tcpLayer->getSrcPort();
    uint16_t dstPort = tcpLayer->getDstPort();
    QString srcServer = QString("%1:%2 -> %3:%4").arg(srcAddr).arg(srcPort).arg(dstAddr).arg(dstPort);

    // 检查超时 - 与JS版本一致（30秒）
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
    if (tcpLastTime && currentTime - tcpLastTime > 30000) {
        WARN_LOG("Cannot capture the next packet! Is the game closed or disconnected?");
        currentServer.clear();
        clearTcpCache();
    }

    // 服务器识别 - 完全模仿JavaScript版本的逻辑
    if (currentServer != srcServer) {
        if (identifyGameServer(tcpData, srcServer)) {
            currentServer = srcServer;
            clearTcpCache();
            emit serverDetected(currentServer);
            INFO_LOG(QString("Got Scene Server Address: %1").arg(currentServer));
        }
        return;
    }

    // TCP重组 - 完全按照JavaScript版本的逻辑
    quint32 seqNum = qFromBigEndian(tcpLayer->getTcpHeader()->sequenceNumber);

    // 第一个包的处理 - 与JS版本完全一致
    if (isFirstPacket && tcpData.length() > 4) {
        quint32 packetLen = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar*>(tcpData.constData()));
        if (packetLen < 999999) { // 与JS版本一致的验证
            tcpNextSeq = seqNum;
            isFirstPacket = false;
            DEBUG_LOG(QString("Setting initial TCP seq: %1").arg(tcpNextSeq), "debug");
        }
    }

    if (isFirstPacket) return; // 还没找到有效的起始点

    DEBUG_LOG(QString("TCP seq: %1, next: %2").arg(seqNum).arg(tcpNextSeq), "debug");

    // 缓存TCP段
    tcpCache.addPacket(seqNum, tcpData);

    // 重组TCP流 - 完全模仿JavaScript的while循环
    while (tcpCache.hasPacket(tcpNextSeq)) {
        QByteArray nextData = tcpCache.takePacket(tcpNextSeq);
        if (nextData.isEmpty()) break;

        // 连接数据 - 模仿JavaScript的Buffer.concat
        if (tcpDataBuffer.isEmpty()) {
            tcpDataBuffer = nextData;
        } else {
            tcpDataBuffer.append(nextData);
        }

        // 更新下一个序列号 - 使用无符号32位运算，与JS的>>> 0一致
        tcpNextSeq = (tcpNextSeq + static_cast<quint32>(nextData.length())) & 0xFFFFFFFF;
        tcpLastTime = currentTime;

        DEBUG_LOG(QString("TCP reassembled, buffer size: %1, next seq: %2")
                      .arg(tcpDataBuffer.length()).arg(tcpNextSeq), "debug");
    }

    // 处理完整的数据包 - 与JavaScript版本一致的循环
    while (tcpDataBuffer.length() > 4) {
        quint32 packetLen = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar*>(tcpDataBuffer.constData()));

        if (tcpDataBuffer.length() >= static_cast<int>(packetLen)) {
            QByteArray packet = tcpDataBuffer.left(packetLen);
            tcpDataBuffer.remove(0, packetLen);

            DEBUG_LOG(QString("Processing complete packet, length: %1").arg(packetLen), "debug");
            processPacket(packet);
        } else {
            if (packetLen > 999999) {
                ERROR_LOG(QString("Invalid Length!! %1, %2").arg(tcpDataBuffer.length()).arg(packetLen));
                clearTcpCache();
            }
            break;
        }
    }
}

bool PacketCaptureWorker::identifyGameServer(const QByteArray& tcpData, const QString& srcServer) {
    try {
        if (tcpData.length() < 32) return false;

        // 检查是否为未压缩包 - 与JS版本一致: buf[4] == 0
        if (tcpData[4] != 0) return false;

        QByteArray data = tcpData.mid(10);
        if (data.isEmpty()) return false;

        // 简化的流式处理 - 模仿JavaScript的Readable.from
        int offset = 0;
        while (offset + 4 < data.length()) {
            quint32 msgLen = qFromBigEndian<quint32>(
                reinterpret_cast<const uchar*>(data.constData() + offset));

            if (offset + 4 + msgLen > data.length()) break;

            QByteArray msgData = data.mid(offset + 4, msgLen - 4);

            // 检查游戏协议签名 - 与JS版本一致
            QByteArray signature = QByteArray::fromHex("006333534200"); // [0x00, 0x63, 0x33, 0x53, 0x42, 0x00]
            if (msgData.length() > 5 + signature.length()) {
                QByteArray signatureArea = msgData.mid(5, signature.length());
                if (signatureArea == signature) {
                    DEBUG_LOG("Found game protocol signature", "debug");
                    return true;
                }
            }

            offset += msgLen;
        }
    } catch (...) {
        // 忽略异常，与JS版本一致
    }
    return false;
}

void PacketCaptureWorker::processPacket(QByteArray& buffer) {
    try {
        if (buffer.length() < 32) return;

        // 检查压缩标志 - 与JS版本完全一致: buf[4] & 0x80
        if (buffer[4] & 0x80) { // ZSTD压缩
            DEBUG_LOG("Processing ZSTD compressed packet", "debug");

            // 提取压缩数据 - buf.subarray(10)
            QByteArray compressedData = buffer.mid(10);

            if (compressedData.isEmpty()) {
                WARN_LOG("Empty compressed data");
                return;
            }

            // 使用ZSTD解压缩
            size_t decompressedSize = ZSTD_getFrameContentSize(
                compressedData.constData(), compressedData.size());

            if (decompressedSize == ZSTD_CONTENTSIZE_ERROR) {
                WARN_LOG("ZSTD: Cannot determine decompressed size - invalid format");
                return;
            }

            if (decompressedSize == ZSTD_CONTENTSIZE_UNKNOWN) {
                // 对于未知大小，使用启发式估计
                decompressedSize = compressedData.size() * 4; // 假设4倍压缩比
                DEBUG_LOG(QString("ZSTD: Unknown size, estimating: %1").arg(decompressedSize), "debug");
            }

            // 限制最大解压缩大小
            const size_t MAX_DECOMPRESSED_SIZE = 16 * 1024 * 1024; // 16MB
            if (decompressedSize > MAX_DECOMPRESSED_SIZE) {
                WARN_LOG(QString("Decompressed size too large: %1").arg(decompressedSize));
                return;
            }

            std::vector<char> decompressedBuffer(decompressedSize);
            size_t result = ZSTD_decompress(
                decompressedBuffer.data(), decompressedSize,
                compressedData.constData(), compressedData.size());

            if (ZSTD_isError(result)) {
                WARN_LOG(QString("ZSTD decompression failed: %1").arg(ZSTD_getErrorName(result)));
                return;
            }

            // 重构buffer - 模仿JS版本的Buffer.concat([buf.subarray(0, 10), decompressed])
            QByteArray newBuffer = buffer.left(10) +
                                   QByteArray(decompressedBuffer.data(), result);
            buffer = std::move(newBuffer);

            DEBUG_LOG(QString("ZSTD decompression successful: %1 -> %2 bytes")
                          .arg(compressedData.size()).arg(result), "debug");
        }

        // 处理游戏数据 - const data = buf.subarray(10)
        QByteArray gameData = buffer.mid(10);
        if (!gameData.isEmpty()) {
            processGameData(gameData);
        }

    } catch (const std::exception& e) {
        DEBUG_LOG(QString("Packet processing exception: %1").arg(e.what()), "debug");
    } catch (...) {
        DEBUG_LOG("Packet processing unknown exception", "debug");
    }
}

void PacketCaptureWorker::processGameData(const QByteArray& data) {
    // 模仿JavaScript版本的流式处理
    int offset = 0;
    int messageCount = 0;

    while (offset + 4 < data.size()) {
        // 读取消息长度
        quint32 msgLen = qFromBigEndian<quint32>(
            reinterpret_cast<const uchar*>(data.constData() + offset));

        if (msgLen < 4) break;

        if (offset + 4 + msgLen > data.size()) break;

        QByteArray msgData = data.mid(offset + 4, msgLen - 4);

        if (msgData.size() > 18) {
            // 提取protobuf数据
            QByteArray protobufData = msgData.mid(18);

            // 解析protobuf
            auto protobufMessage = parseProtobuf(protobufData);

            if (protobufMessage) {
                // 检查是否为玩家UID消息 - data1[17] === 0x2e
                if (msgData.size() > 17 && static_cast<uchar>(msgData[17]) == 0x2e) {
                    DEBUG_LOG("Detected UID message type(0x2e)", "debug");
                    handlePlayerUidMessage(protobufMessage);
                }

                // 处理伤害数据
                processDamageData(protobufMessage, userUid);
            }
        }

        offset += msgLen;
        messageCount++;

        // 限制处理消息数量
        if (messageCount > 50) break;
    }
}

void PacketCaptureWorker::handlePlayerUidMessage(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& message) {
    // 对应JS中的 body = body[1]; if (body[5])
    if (message->hasField(1)) {
        QVariant field1 = message->getField(1);
        if (field1.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
            auto subMessage = field1.value<std::shared_ptr<ProtobufDecoder::ProtoMessage>>();
            if (subMessage && subMessage->hasField(5)) {
                QVariant uidVariant = subMessage->getField(5);
                quint64 rawUid = uidVariant.toULongLong();
                quint64 uid = rawUid >> 16; // 对应JS中的BigInt(body[5]) >> 16n

                if (userUid != uid && uid > 0) {
                    userUid = uid;
                    INFO_LOG(QString("Got player UID! UID: %1").arg(uid));
                    emit playerUidDetected(userUid);
                }
            }
        }
    }
}

std::shared_ptr<ProtobufDecoder::ProtoMessage> PacketCaptureWorker::parseProtobuf(const QByteArray& data) {
    if (data.isEmpty()) return nullptr;

    try {
        auto message = ProtobufDecoder::decode(data);
        if (message && !message->getFieldTags().isEmpty()) {
            return message;
        }
    } catch (const std::exception& e) {
        DEBUG_LOG(QString("Protobuf parse exception: %1").arg(e.what()), "debug");
    } catch (...) {
        DEBUG_LOG("Protobuf parse unknown exception", "debug");
    }

    return nullptr;
}

void PacketCaptureWorker::processDamageData(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& message, quint64 operatorUid) {
    if (!message) return;

    // 查找伤害相关字段 (对应JS中的 body[1])
    if (message->hasField(1)) {
        QVariant field1 = message->getField(1);

        // 处理数组形式的字段1
        QVariantList hitsList;
        if (field1.type() == QVariant::List) {
            hitsList = field1.toList();
        } else if (field1.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
            hitsList.append(field1);
        } else {
            return;
        }

        for (const QVariant& hitVariant : hitsList) {
            if (!hitVariant.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
                continue;
            }

            auto hitMessage = hitVariant.value<std::shared_ptr<ProtobufDecoder::ProtoMessage>>();
            if (!hitMessage) continue;

            // 查找字段7（伤害信息）- 对应JS中的 b[7] && b[7][2]
            if (hitMessage->hasField(7)) {
                QVariant field7 = hitMessage->getField(7);

                if (field7.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
                    auto damageMessage = field7.value<std::shared_ptr<ProtobufDecoder::ProtoMessage>>();
                    if (!damageMessage) continue;

                    // 查找字段2（伤害列表）
                    if (damageMessage->hasField(2)) {
                        QVariant damageField = damageMessage->getField(2);

                        QVariantList damageList;
                        if (damageField.type() == QVariant::List) {
                            damageList = damageField.toList();
                        } else if (damageField.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
                            damageList.append(damageField);
                        } else {
                            continue;
                        }

                        for (const QVariant& damageVariant : damageList) {
                            if (!damageVariant.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
                                continue;
                            }

                            auto singleDamage = damageVariant.value<std::shared_ptr<ProtobufDecoder::ProtoMessage>>();
                            if (!singleDamage) continue;

                            // 解析伤害信息
                            parseSingleDamageEvent(singleDamage, operatorUid);
                        }
                    }
                }
            }
        }
    }
}

void PacketCaptureWorker::parseSingleDamageEvent(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& damageMessage, quint64 defaultOperatorUid) {
    if (!damageMessage) return;

    // 解析伤害字段 - 完全按照JavaScript版本的字段映射
    quint32 skill = 0;
    quint64 damage = 0;
    quint64 luckyValue = 0;
    quint64 hpLessenValue = 0;
    bool isMiss = false;
    bool isCrit = false;
    quint64 operatorUid = defaultOperatorUid;

    // 字段12: 技能ID - const skill = hit[12]
    if (damageMessage->hasField(12)) {
        skill = damageMessage->getField(12).toUInt();
    }

    // 检查技能类型 - typeof skill !== 'number'
    if (skill == 0) return; // 对应JS中的区分伤害和治疗

    // 字段6: 普通伤害值 - const value = hit[6]
    if (damageMessage->hasField(6)) {
        damage = damageMessage->getField(6).toULongLong();
    }

    // 字段8: 幸运伤害值 - const luckyValue = hit[8]
    if (damageMessage->hasField(8)) {
        luckyValue = damageMessage->getField(8).toULongLong();
    }

    // 字段2: 是否Miss - const isMiss = hit[2]
    if (damageMessage->hasField(2)) {
        isMiss = damageMessage->getField(2).toBool();
    }

    // 字段5: 是否暴击 - const isCrit = hit[5]
    if (damageMessage->hasField(5)) {
        isCrit = damageMessage->getField(5).toBool();
    }

    // 字段9: HP减少值 - const hpLessenValue = hit[9] ?? 0
    if (damageMessage->hasField(9)) {
        hpLessenValue = damageMessage->getField(9).toULongLong();
    }

    // 字段21或字段11: 操作者ID - BigInt(hit[21] || hit[11])
    quint64 fullId = 0;
    if (damageMessage->hasField(21)) {
        fullId = damageMessage->getField(21).toULongLong();
    } else if (damageMessage->hasField(11)) {
        fullId = damageMessage->getField(11).toULongLong();
    }

    if (fullId > 0) {
        // 检查是否为玩家攻击 - (BigInt(hit[21] || hit[11]) & 0xffffn) === 640n
        quint64 entityType = fullId & 0xFFFF;
        if (entityType != 640) {
            return; // 排除怪物攻击
        }

        // 提取操作者UID - BigInt(hit[21] || hit[11]) >> 16n
        operatorUid = fullId >> 16;
    }

    // 如果没有操作者UID，跳过
    if (operatorUid == 0) return;

    // 如果Miss，跳过
    if (isMiss) return;

    // 确定最终伤害值 - const damage = value ?? luckyValue
    quint64 finalDamage = damage > 0 ? damage : luckyValue;
    if (finalDamage == 0) return;

    // 判断是否为幸运攻击
    bool isLucky = (luckyValue > 0);

    // 发出伤害事件信号
    emit damageEvent(operatorUid, skill, finalDamage, hpLessenValue, isCrit, isLucky);
}

void PacketCaptureWorker::clearTcpCache() {
    // 完全模仿JavaScript版本的clearTcpCache
    tcpDataBuffer.clear();      // _data = Buffer.alloc(0)
    tcpNextSeq = 0;             // tcp_next_seq = -1 (我们用0表示未初始化)
    isFirstPacket = true;       // 重置第一个包标记
    tcpLastTime = 0;            // tcp_last_time = 0
    tcpCache.clear();           // tcp_cache = {}, tcp_cache_size = 0
}

// PacketCapturer Implementation - 简化线程管理
PacketCapturer::PacketCapturer(QObject* parent)
    : QObject(parent)
    , workerThread(nullptr)
    , worker(nullptr)
    , dpsTimer(new QTimer(this))
    , capturing(false)
    , currentUid(0)
{
    initializeRealtimeDpsTimer();

    // 获取设备列表
    const std::vector<pcpp::PcapLiveDevice*>& devList =
        pcpp::PcapLiveDeviceList::getInstance().getPcapLiveDevicesList();

    for (const auto& dev : devList) {
        QString devName = QString::fromStdString(dev->getDesc().empty() ?
                                                     dev->getName() : dev->getDesc());
        deviceList.append(devName);
    }
}

PacketCapturer::~PacketCapturer() {
    stopCapture();
}

QStringList PacketCapturer::getAvailableDevices() {
    return deviceList;
}

bool PacketCapturer::startCapture(int deviceIndex) {
    if (capturing || deviceIndex < 0 || deviceIndex >= deviceList.size()) {
        return false;
    }

    // 创建工作线程 - 保持线程架构但简化逻辑
    workerThread = new QThread(this);
    worker = new PacketCaptureWorker();
    worker->moveToThread(workerThread);

    // 连接信号
    connect(workerThread, &QThread::started, worker, &PacketCaptureWorker::startCapture);
    connect(worker, &PacketCaptureWorker::serverDetected,
            this, &PacketCapturer::onServerDetected);
    connect(worker, &PacketCaptureWorker::playerUidDetected,
            this, &PacketCapturer::onPlayerUidDetected);
    connect(worker, &PacketCaptureWorker::damageEvent,
            this, &PacketCapturer::onDamageEvent);
    connect(worker, &PacketCaptureWorker::errorOccurred,
            this, &PacketCapturer::onWorkerError);
    connect(worker, &PacketCaptureWorker::logMessage,
            this, &PacketCapturer::onWorkerLog);

    // 初始化设备
    QString deviceName = deviceList[deviceIndex];
    if (!worker->initializeCapture(deviceName)) {
        delete worker;
        delete workerThread;
        worker = nullptr;
        workerThread = nullptr;
        return false;
    }

    // 启动线程
    workerThread->start();
    capturing = true;

    emit captureStarted();
    INFO_LOG(QString("开始捕获设备: %1").arg(deviceName));

    return true;
}

void PacketCapturer::stopCapture() {
    if (!capturing) return;

    capturing = false;

    if (worker) {
        worker->stopCapture();
    }

    if (workerThread) {
        workerThread->quit();
        workerThread->wait(5000);
        delete worker;
        delete workerThread;
        worker = nullptr;
        workerThread = nullptr;
    }

    currentServer.clear();
    currentUid = 0;

    emit captureStopped();
    INFO_LOG("抓包已停止");
}

QJsonObject PacketCapturer::getStatsData() const {
    QMutexLocker locker(const_cast<QMutex*>(&statsMutex));

    QJsonObject result;
    QJsonObject users;

    for (auto it = userStats.begin(); it != userStats.end(); ++it) {
        quint64 uid = it.key();
        const UserStats& stats = it.value();

        QJsonObject user;
        user["realtime_dps"] = static_cast<qint64>(stats.realtimeDps.value);
        user["realtime_dps_max"] = static_cast<qint64>(stats.realtimeDps.max);
        user["total_dps"] = stats.getTotalDps();

        QJsonObject totalDamage;
        totalDamage["normal"] = static_cast<qint64>(stats.totalDamage.normal);
        totalDamage["critical"] = static_cast<qint64>(stats.totalDamage.critical);
        totalDamage["lucky"] = static_cast<qint64>(stats.totalDamage.lucky);
        totalDamage["crit_lucky"] = static_cast<qint64>(stats.totalDamage.crit_lucky);
        totalDamage["hpLessen"] = static_cast<qint64>(stats.totalDamage.hpLessen);
        totalDamage["total"] = static_cast<qint64>(stats.totalDamage.total);
        user["total_damage"] = totalDamage;

        QJsonObject totalCount;
        totalCount["normal"] = static_cast<int>(stats.totalCount.normal);
        totalCount["critical"] = static_cast<int>(stats.totalCount.critical);
        totalCount["lucky"] = static_cast<int>(stats.totalCount.lucky);
        totalCount["total"] = static_cast<int>(stats.totalCount.total);
        user["total_count"] = totalCount;

        users[QString::number(uid)] = user;
    }

    result["code"] = 0;
    result["user"] = users;

    return result;
}

void PacketCapturer::clearStats() {
    QMutexLocker locker(&statsMutex);
    userStats.clear();
    emit statsUpdated();
    INFO_LOG("统计数据已清除");
}

void PacketCapturer::initializeRealtimeDpsTimer() {
    // 与JavaScript版本一致的100ms更新间隔
    connect(dpsTimer, &QTimer::timeout, this, &PacketCapturer::updateRealtimeDps);
    dpsTimer->start(100);
}

void PacketCapturer::onServerDetected(const QString& serverInfo) {
    currentServer = serverInfo;
    emit serverDetected(serverInfo);
}

void PacketCapturer::onPlayerUidDetected(quint64 uid) {
    currentUid = uid;
    emit playerDetected(uid);
}

void PacketCapturer::onDamageEvent(quint64 operatorUid, quint32 skill, quint64 damage,
                                   quint64 hpLessen, bool isCrit, bool isLucky) {
    QMutexLocker locker(&statsMutex);

    UserStats& stats = userStats[operatorUid];
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();

    // 更新伤害统计 - 完全按照JavaScript版本的逻辑
    if (isCrit) {
        stats.totalCount.critical++;
        if (isLucky) {
            stats.totalDamage.crit_lucky += damage;
            stats.totalCount.lucky++;
        } else {
            stats.totalDamage.critical += damage;
        }
    } else if (isLucky) {
        stats.totalDamage.lucky += damage;
        stats.totalCount.lucky++;
    } else {
        stats.totalDamage.normal += damage;
        stats.totalCount.normal++;
    }

    stats.totalDamage.total += damage;
    stats.totalDamage.hpLessen += hpLessen;
    stats.totalCount.total++;

    // 更新DPS窗口
    stats.dpsWindow.enqueue({currentTime, damage});

    // 更新时间记录 - 对应JS版本的damage_time逻辑
    if (stats.damageTime.isEmpty()) {
        stats.damageTime.append(currentTime);
        stats.damageTime.append(currentTime);
    } else {
        stats.damageTime[1] = currentTime;
    }

    emit statsUpdated();

    // 构建额外信息 - 对应JS版本的extra数组
    QStringList extras;
    if (isCrit) extras << "Crit";
    if (isLucky) extras << "Lucky";
    if (extras.isEmpty()) extras << "Normal";

    INFO_LOG(QString("User: %1 Skill: %2 Damage/Healing: %3 HpLessen: %4 Extra: %5")
                 .arg(operatorUid).arg(skill).arg(damage)
                 .arg(hpLessen).arg(extras.join("|")));
}

void PacketCapturer::onWorkerError(const QString& error) {
    emit errorOccurred(error);
}

void PacketCapturer::onWorkerLog(const QString& message) {
    emit logMessage(message);
}

void PacketCapturer::updateRealtimeDps() {
    QMutexLocker locker(&statsMutex);
    qint64 currentTime = QDateTime::currentMSecsSinceEpoch();

    // 完全模仿JavaScript版本的实时DPS计算
    for (auto it = userStats.begin(); it != userStats.end(); ++it) {
        UserStats& stats = it.value();

        // 清理1秒前的DPS数据 - 对应JS版本的while循环
        while (!stats.dpsWindow.isEmpty() &&
               currentTime - stats.dpsWindow.head().time > 1000) {
            stats.dpsWindow.dequeue();
        }

        // 计算当前DPS
        quint64 currentDps = 0;
        for (const auto& entry : stats.dpsWindow) {
            currentDps += entry.damage;
        }

        stats.realtimeDps.value = currentDps;
        if (currentDps > stats.realtimeDps.max) {
            stats.realtimeDps.max = currentDps;
        }
    }
}
