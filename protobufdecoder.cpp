#include "ProtobufDecoder.h"
#include <QDataStream>
#include <QBuffer>
#include <QtEndian>
#include <QJsonDocument>

// 注册自定义类型
static int protobufMessageTypeId = qRegisterMetaType<std::shared_ptr<ProtobufDecoder::ProtoMessage>>();
static int longBitsTypeId = qRegisterMetaType<ProtobufDecoder::LongBits>();

// ProtoMessage 实现
ProtobufDecoder::ProtoMessage::ProtoMessage(const QByteArray& rawData)
    : rawData(rawData)
{
}

QString ProtobufDecoder::ProtoMessage::toString() const
{
    return QString::fromLatin1(rawData);
}

QString ProtobufDecoder::ProtoMessage::toHex() const
{
    return rawData.toHex();
}

QString ProtobufDecoder::ProtoMessage::toBase64() const
{
    return rawData.toBase64();
}

QVariant ProtobufDecoder::ProtoMessage::getField(int tag) const
{
    return fields.value(tag);
}

void ProtobufDecoder::ProtoMessage::setField(int tag, const QVariant& value)
{
    fields[tag] = value;
}

bool ProtobufDecoder::ProtoMessage::hasField(int tag) const
{
    return fields.contains(tag);
}

QList<int> ProtobufDecoder::ProtoMessage::getFieldTags() const
{
    return fields.keys();
}

QJsonObject ProtobufDecoder::ProtoMessage::toJson() const
{
    QJsonObject result;

    for (auto it = fields.begin(); it != fields.end(); ++it) {
        int tag = it.key();
        QVariant value = it.value();

        if (value.type() == QVariant::List) {
            QJsonArray array;
            QVariantList list = value.toList();
            for (const QVariant& item : list) {
                if (item.canConvert<std::shared_ptr<ProtoMessage>>()) {
                    auto msg = item.value<std::shared_ptr<ProtoMessage>>();
                    array.append(msg->toJson());
                } else {
                    array.append(QJsonValue::fromVariant(item));
                }
            }
            result[QString::number(tag)] = array;
        } else if (value.canConvert<std::shared_ptr<ProtoMessage>>()) {
            auto msg = value.value<std::shared_ptr<ProtoMessage>>();
            result[QString::number(tag)] = msg->toJson();
        } else {
            result[QString::number(tag)] = QJsonValue::fromVariant(value);
        }
    }

    return result;
}

void ProtobufDecoder::ProtoMessage::debug() const
{
    qDebug() << "ProtoMessage:";
    qDebug() << "  Raw data size:" << rawData.size();
    qDebug() << "  Raw data (hex):" << toHex().left(64) + "...";
    qDebug() << "  Fields count:" << fields.size();

    for (auto it = fields.begin(); it != fields.end(); ++it) {
        QString valueInfo;
        QVariant value = it.value();

        if (value.canConvert<std::shared_ptr<ProtoMessage>>()) {
            valueInfo = "[ProtoMessage]";
        } else if (value.type() == QVariant::List) {
            valueInfo = QString("[Array with %1 items]").arg(value.toList().size());
        } else {
            valueInfo = value.toString();
        }

        qDebug() << "    Tag" << it.key() << ":" << valueInfo;
    }
}

// LongBits 实现
QVariant ProtobufDecoder::LongBits::toVariant() const
{
    // 对应JS中的long2int函数逻辑
    if (high == 0) {
        return static_cast<quint32>(low);
    }

    // 组合成64位数值
    quint64 bigint = (static_cast<quint64>(high) << 32) | (static_cast<quint64>(low) & 0xFFFFFFFF);
    qint64 intValue = static_cast<qint64>(bigint);

    // 检查是否在安全整数范围内
    if (intValue >= -9007199254740991LL && intValue <= 9007199254740991LL) {
        return intValue;
    }

    return bigint;
}

qint64 ProtobufDecoder::LongBits::toInt64() const
{
    quint64 bigint = (static_cast<quint64>(high) << 32) | (static_cast<quint64>(low) & 0xFFFFFFFF);
    return static_cast<qint64>(bigint);
}

quint64 ProtobufDecoder::LongBits::toUInt64() const
{
    return (static_cast<quint64>(high) << 32) | (static_cast<quint64>(low) & 0xFFFFFFFF);
}

ProtobufDecoder::LongBits ProtobufDecoder::LongBits::fromBytes(const QByteArray& data, int offset)
{
    if (offset + 8 > data.size()) {
        return LongBits(0, 0);
    }

    quint32 low = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar*>(data.constData() + offset));
    quint32 high = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar*>(data.constData() + offset + 4));

    return LongBits(low, high);
}

// Reader 实现 - 增强错误处理
ProtobufDecoder::Reader::Reader(const QByteArray& buffer)
    : buf(buffer), pos(0)
{
}

quint32 ProtobufDecoder::Reader::uint32()
{
    quint32 value = 0;
    int shift = 0;
    int bytesRead = 0;
    const int maxBytes = 5; // varint32最多5个字节

    while (pos < buf.size() && bytesRead < maxBytes) {
        quint8 byte = static_cast<quint8>(buf[pos++]);
        bytesRead++;

        value |= static_cast<quint32>(byte & 0x7F) << shift;

        if ((byte & 0x80) == 0) {
            return value;
        }

        shift += 7;
    }

    // 如果到达这里，说明varint过长或缓冲区结束
    // 返回已读取的部分，而不是抛出异常
    return value;
}

ProtobufDecoder::LongBits ProtobufDecoder::Reader::int64()
{
    return readVarint64();
}

ProtobufDecoder::LongBits ProtobufDecoder::Reader::fixed64()
{
    if (pos + 8 > buf.size()) {
        // 缓冲区不足，返回零值而不是抛出异常
        pos = buf.size(); // 移动到末尾
        return LongBits(0, 0);
    }

    LongBits result = LongBits::fromBytes(buf, pos);
    pos += 8;
    return result;
}

quint32 ProtobufDecoder::Reader::fixed32()
{
    if (pos + 4 > buf.size()) {
        // 缓冲区不足，返回零值
        pos = buf.size(); // 移动到末尾
        return 0;
    }

    quint32 value = qFromLittleEndian<quint32>(
        reinterpret_cast<const uchar*>(buf.constData() + pos));
    pos += 4;
    return value;
}

QByteArray ProtobufDecoder::Reader::bytes()
{
    if (pos >= buf.size()) {
        return QByteArray();
    }

    quint32 length = uint32();

    // 检查长度是否合理
    if (length > static_cast<quint32>(buf.size() - pos)) {
        // 长度超出剩余缓冲区，取剩余所有数据
        QByteArray result = buf.mid(pos);
        pos = buf.size();
        return result;
    }

    QByteArray result = buf.mid(pos, length);
    pos += length;
    return result;
}

QString ProtobufDecoder::Reader::string()
{
    QByteArray bytes = this->bytes();
    return QString::fromUtf8(bytes);
}

ProtobufDecoder::LongBits ProtobufDecoder::Reader::readVarint64()
{
    quint32 low = 0;
    quint32 high = 0;
    int shift = 0;
    int bytesRead = 0;
    const int maxBytes = 10; // varint64最多10个字节

    // 读取低32位
    while (pos < buf.size() && shift < 28 && bytesRead < maxBytes) {
        quint8 byte = static_cast<quint8>(buf[pos++]);
        bytesRead++;

        low |= static_cast<quint32>(byte & 0x7F) << shift;

        if ((byte & 0x80) == 0) {
            return LongBits(low, high);
        }

        shift += 7;
    }

    if (pos >= buf.size() || bytesRead >= maxBytes) {
        return LongBits(low, high);
    }

    // 读取第5个字节（部分高位）
    quint8 byte = static_cast<quint8>(buf[pos++]);
    bytesRead++;

    low |= static_cast<quint32>(byte & 0x0F) << 28;
    high |= static_cast<quint32>(byte & 0x70) >> 4;

    if ((byte & 0x80) == 0) {
        return LongBits(low, high);
    }

    // 读取高位
    shift = 3;
    while (pos < buf.size() && shift < 32 && bytesRead < maxBytes) {
        byte = static_cast<quint8>(buf[pos++]);
        bytesRead++;

        high |= static_cast<quint32>(byte & 0x7F) << shift;

        if ((byte & 0x80) == 0) {
            return LongBits(low, high);
        }

        shift += 7;
    }

    return LongBits(low, high);
}

// ProtobufDecoder 主类实现 - 增强错误处理
ProtobufDecoder::ProtobufDecoder()
{
}

ProtobufDecoder::~ProtobufDecoder()
{
}

std::shared_ptr<ProtobufDecoder::ProtoMessage> ProtobufDecoder::decode(const QByteArray& data)
{
    if (data.isEmpty()) {
        return std::make_shared<ProtoMessage>();
    }

    auto message = std::make_shared<ProtoMessage>(data);

    try {
        Reader reader(data);

        while (!reader.isAtEnd()) {
            // 保存当前位置，用于错误恢复
            int currentPos = reader.getPosition();

            // 读取字段头
            quint32 header = reader.uint32();

            // 如果读取失败（位置没有改变），跳出循环
            if (reader.getPosition() == currentPos) {
                break;
            }

            int tag = header >> 3;
            int wireType = header & 0x7;

            // 基本验证
            if (tag <= 0 || wireType > 5) {
                // 无效的tag或wireType，尝试继续
                continue;
            }

            QVariant value;
            bool parseSuccess = true;

            // 根据wire type解析值
            switch (wireType) {
            case 0: // VARINT
            {
                LongBits longValue = reader.int64();
                value = long2int(longValue);
                break;
            }

            case 1: // FIXED64
            {
                LongBits longValue = reader.fixed64();
                value = long2int(longValue);
                break;
            }

            case 2: // LENGTH_DELIMITED
            {
                QByteArray bytes = reader.bytes();

                // 如果读取的字节为空，跳过这个字段
                if (bytes.isEmpty()) {
                    parseSuccess = false;
                    break;
                }

                // 尝试解析为嵌套消息
                std::shared_ptr<ProtoMessage> decoded;
                try {
                    decoded = decode(bytes);
                    // 只有成功解析且有字段时才认为是嵌套消息
                    if (decoded && !decoded->getFieldTags().isEmpty()) {
                        // 创建新的Proto对象并复制字段
                        auto proto = std::make_shared<ProtoMessage>(bytes);
                        for (int decodedTag : decoded->getFieldTags()) {
                            proto->setField(decodedTag, decoded->getField(decodedTag));
                        }
                        value = QVariant::fromValue(proto);
                    } else {
                        // 作为普通字节数据处理
                        value = QVariant::fromValue(std::make_shared<ProtoMessage>(bytes));
                    }
                } catch (...) {
                    // 解析失败，作为原始数据处理
                    value = QVariant::fromValue(std::make_shared<ProtoMessage>(bytes));
                }
                break;
            }

            case 5: // FIXED32
            {
                value = reader.fixed32();
                break;
            }

            default:
                // 未知类型，跳过
                parseSuccess = false;
                break;
            }

            if (!parseSuccess) {
                continue;
            }

            // 处理重复字段
            if (message->hasField(tag)) {
                QVariant existing = message->getField(tag);
                if (existing.type() == QVariant::List) {
                    QVariantList list = existing.toList();
                    list.append(value);
                    message->setField(tag, list);
                } else {
                    QVariantList list;
                    list.append(existing);
                    list.append(value);
                    message->setField(tag, list);
                }
            } else {
                message->setField(tag, value);
            }
        }

    } catch (const std::exception& e) {
// 静默处理错误，只在调试模式下输出
#ifdef QT_DEBUG
        qDebug() << "Protobuf decode warning:" << e.what();
#endif
    } catch (...) {
#ifdef QT_DEBUG
        qDebug() << "Unknown protobuf decode warning";
#endif
    }

    return message;
}

QVariant ProtobufDecoder::long2int(const LongBits& longBits)
{
    return longBits.toVariant();
}

QByteArray ProtobufDecoder::encode(const std::shared_ptr<ProtoMessage>& message)
{
    if (!message) {
        return QByteArray();
    }

    QByteArray result;

    try {
        QList<int> tags = message->getFieldTags();
        for (int tag : tags) {
            QVariant value = message->getField(tag);

            if (value.type() == QVariant::List) {
                QVariantList list = value.toList();
                for (const QVariant& item : list) {
                    encodeValue(result, tag, item);
                }
            } else {
                encodeValue(result, tag, value);
            }
        }
    } catch (...) {
#ifdef QT_DEBUG
        qDebug() << "Protobuf encode warning";
#endif
    }

    return result;
}

void ProtobufDecoder::encodeValue(QByteArray& output, int tag, const QVariant& value)
{
    if (value.isNull()) {
        return;
    }

    try {
        int wireType = 2; // 默认为LENGTH_DELIMITED
        QByteArray encodedValue;

        if (value.type() == QVariant::Int || value.type() == QVariant::UInt ||
            value.type() == QVariant::LongLong || value.type() == QVariant::ULongLong) {
            wireType = 0; // VARINT
            qint64 intValue = value.toLongLong();

            // 编码varint
            quint64 uintValue = static_cast<quint64>(intValue);
            while (uintValue >= 0x80) {
                encodedValue.append(static_cast<char>((uintValue & 0x7F) | 0x80));
                uintValue >>= 7;
            }
            encodedValue.append(static_cast<char>(uintValue & 0x7F));
        } else if (value.type() == QVariant::String) {
            QByteArray utf8 = value.toString().toUtf8();
            writeVarint(encodedValue, utf8.size());
            encodedValue.append(utf8);
        } else if (value.type() == QVariant::ByteArray) {
            QByteArray bytes = value.toByteArray();
            writeVarint(encodedValue, bytes.size());
            encodedValue.append(bytes);
        } else if (value.canConvert<std::shared_ptr<ProtoMessage>>()) {
            auto nested = value.value<std::shared_ptr<ProtoMessage>>();
            QByteArray nestedData = encode(nested);
            writeVarint(encodedValue, nestedData.size());
            encodedValue.append(nestedData);
        } else {
            return; // 无法编码的类型
        }

        // 写入标签和wire type
        writeTag(output, tag, wireType);
        output.append(encodedValue);
    } catch (...) {
// 编码单个值失败，跳过
#ifdef QT_DEBUG
        qDebug() << "Failed to encode field" << tag;
#endif
    }
}

void ProtobufDecoder::writeVarint(QByteArray& output, quint64 value)
{
    while (value >= 0x80) {
        output.append(static_cast<char>((value & 0x7F) | 0x80));
        value >>= 7;
    }
    output.append(static_cast<char>(value & 0x7F));
}

void ProtobufDecoder::writeTag(QByteArray& output, int tag, int wireType)
{
    writeVarint(output, (static_cast<quint64>(tag) << 3) | wireType);
}

std::shared_ptr<ProtobufDecoder::ProtoMessage> ProtobufDecoder::fromJson(const QJsonObject& json)
{
    auto message = std::make_shared<ProtoMessage>();

    try {
        for (auto it = json.begin(); it != json.end(); ++it) {
            bool ok;
            int tag = it.key().toInt(&ok);
            if (!ok) continue;

            QJsonValue jsonValue = it.value();
            QVariant value;

            if (jsonValue.isArray()) {
                QVariantList list;
                QJsonArray array = jsonValue.toArray();
                for (const QJsonValue& item : array) {
                    if (item.isObject()) {
                        auto nestedMessage = fromJson(item.toObject());
                        list.append(QVariant::fromValue(nestedMessage));
                    } else {
                        list.append(item.toVariant());
                    }
                }
                value = list;
            } else if (jsonValue.isObject()) {
                auto nestedMessage = fromJson(jsonValue.toObject());
                value = QVariant::fromValue(nestedMessage);
            } else {
                value = jsonValue.toVariant();
            }

            message->setField(tag, value);
        }
    } catch (...) {
#ifdef QT_DEBUG
        qDebug() << "JSON conversion warning";
#endif
    }

    return message;
}

// 调试辅助函数
void debugProtobufMessage(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& message,
                          const QString& prefix)
{
    if (!message) {
        qDebug() << prefix << "null message";
        return;
    }

    qDebug() << prefix << "Message fields:";
    QList<int> tags = message->getFieldTags();
    for (int tag : tags) {
        QVariant value = message->getField(tag);
        if (value.canConvert<std::shared_ptr<ProtobufDecoder::ProtoMessage>>()) {
            qDebug() << prefix << "  Tag" << tag << ": [nested message]";
            auto nested = value.value<std::shared_ptr<ProtobufDecoder::ProtoMessage>>();
            debugProtobufMessage(nested, prefix + "    ");
        } else if (value.type() == QVariant::List) {
            qDebug() << prefix << "  Tag" << tag << ": [array with" << value.toList().size() << "items]";
        } else {
            qDebug() << prefix << "  Tag" << tag << ":" << value;
        }
    }
}
