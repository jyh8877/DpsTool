#ifndef PROTOBUF_DECODER_H
#define PROTOBUF_DECODER_H

#include <QByteArray>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QVariant>
#include <QMap>
#include <QDebug>
#include <cstdint>
#include <memory>

/**
 * 基于JavaScript版本的Protobuf解析器 - C++实现
 * 严格按照pb.js的逻辑进行解码
 */
class ProtobufDecoder
{
public:
    /**
     * Proto消息类 - 对应JS中的Proto类
     */
    class ProtoMessage
    {
    public:
        explicit ProtoMessage(const QByteArray& rawData = QByteArray());

        // 数据访问 - 对应JS的方法
        QByteArray getRawData() const { return rawData; }
        QString toString() const;
        QString toHex() const;
        QString toBase64() const;
        QByteArray toBuffer() const { return rawData; }

        // 字段访问
        QVariant getField(int tag) const;
        void setField(int tag, const QVariant& value);
        bool hasField(int tag) const;
        QList<int> getFieldTags() const;

        // 数组操作符重载，模拟JS的行为
        QVariant operator[](int tag) const { return getField(tag); }
        void setFieldValue(int tag, const QVariant& value) { setField(tag, value); }

        // 转换为JSON
        QJsonObject toJson() const;

        // 调试输出
        void debug() const;

    private:
        QByteArray rawData;
        QMap<int, QVariant> fields;

        friend class ProtobufDecoder;
    };

    /**
     * Long类型处理 - 对应JS中的long2int函数
     */
    class LongBits
    {
    public:
        LongBits(quint32 low = 0, quint32 high = 0) : low(low), high(high) {}

        quint32 low;
        quint32 high;

        // 转换为数值 - 对应JS的long2int函数
        QVariant toVariant() const;
        qint64 toInt64() const;
        quint64 toUInt64() const;

        static LongBits fromBytes(const QByteArray& data, int offset);
    };

    /**
     * Reader类 - 对应JS中的pb.Reader
     */
    class Reader
    {
    public:
        explicit Reader(const QByteArray& buffer);

        // 基础读取方法
        quint32 uint32();
        qint32 int32() { return static_cast<qint32>(uint32()); }
        LongBits int64();
        LongBits fixed64();
        quint32 fixed32();
        QByteArray bytes();
        QString string();

        // 状态检查
        bool isAtEnd() const { return pos >= buf.size(); }
        int getPosition() const { return pos; }
        int getLength() const { return buf.size(); }

    private:
        QByteArray buf;
        int pos;

        // 内部辅助方法
        LongBits readVarint64();
    };

public:
    ProtobufDecoder();
    ~ProtobufDecoder();

    /**
     * 解码protobuf数据 - 对应JS中的decode函数
     * 严格按照JavaScript版本的逻辑实现
     * @param data 要解码的二进制数据
     * @return 解码后的Proto消息对象
     */
    static std::shared_ptr<ProtoMessage> decode(const QByteArray& data);

    /**
     * 编码protobuf数据 - 对应JS中的encode函数
     * @param message Proto消息对象
     * @return 编码后的二进制数据
     */
    static QByteArray encode(const std::shared_ptr<ProtoMessage>& message);

    /**
     * 从JSON创建Proto消息
     * @param json JSON对象
     * @return Proto消息对象
     */
    static std::shared_ptr<ProtoMessage> fromJson(const QJsonObject& json);

    /**
     * long2int函数的C++实现 - 对应JS中的long2int
     */
    static QVariant long2int(const LongBits& longBits);

private:
    // 内部辅助方法
    static void encodeValue(QByteArray& output, int tag, const QVariant& value);
    static void writeVarint(QByteArray& output, quint64 value);
    static void writeTag(QByteArray& output, int tag, int wireType);
};

/**
 * 辅助宏和常量
 */
#define PROTOBUF_WIRE_TYPE_VARINT    0
#define PROTOBUF_WIRE_TYPE_FIXED64   1
#define PROTOBUF_WIRE_TYPE_LENGTH    2
#define PROTOBUF_WIRE_TYPE_FIXED32   5

// 调试输出辅助函数
void debugProtobufMessage(const std::shared_ptr<ProtobufDecoder::ProtoMessage>& message,
                          const QString& prefix = "");

// QVariant类型注册
Q_DECLARE_METATYPE(std::shared_ptr<ProtobufDecoder::ProtoMessage>)
Q_DECLARE_METATYPE(ProtobufDecoder::LongBits)

#endif // PROTOBUF_DECODER_H
