#include "MainWindow.h"
#include <QApplication>
#include <QSplitter>
#include <QGridLayout>
#include <QScreen>
#include <QGuiApplication>
#include <QTextStream>
#include <QMap>
QMap<QString,QString> uidMap;
QSet<QString> Playerset;
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , centralWidget(nullptr)
    , packetCapturer(new PacketCapturer(this))
    , displayTimer(new QTimer(this))
    , isCapturing(false)
{
    setupUI();
    setupStatusBar();

    // 连接信号
    connect(packetCapturer, &PacketCapturer::captureStarted,
            this, &MainWindow::onCaptureStarted);
    connect(packetCapturer, &PacketCapturer::captureStopped,
            this, &MainWindow::onCaptureStopped);
    connect(packetCapturer, &PacketCapturer::serverDetected,
            this, &MainWindow::onServerDetected);
    connect(packetCapturer, &PacketCapturer::playerDetected,
            this, &MainWindow::onPlayerDetected);
    connect(packetCapturer, &PacketCapturer::statsUpdated,
            this, &MainWindow::onStatsUpdated);
    connect(packetCapturer, &PacketCapturer::errorOccurred,
            this, &MainWindow::onErrorOccurred);
    connect(packetCapturer, &PacketCapturer::logMessage,
            this, &MainWindow::onLogMessage);

    // 显示更新定时器
    connect(displayTimer, &QTimer::timeout, this, &MainWindow::updateDisplay);
    displayTimer->start(1000); // 每秒更新一次显示

    // 初始化设备列表
    QStringList devices = packetCapturer->getAvailableDevices();
    deviceComboBox->addItems(devices);

    logMessage("程序启动完成", "info");
    logMessage(QString("检测到 %1 个网络设备").arg(devices.size()), "info");

    NewTool = new UpTool(this);
    NewTool->setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint|Qt::Tool);
    NewTool->setAttribute(Qt::WA_TranslucentBackground);
    NewTool->hide();
}

MainWindow::~MainWindow()
{
    if (isCapturing) {
        packetCapturer->stopCapture();
    }
}

void MainWindow::setupUI()
{
    centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    // 主分割器
    mainSplitter = new QSplitter(Qt::Horizontal, this);

    // 左侧控制面板
    QWidget* leftPanel = new QWidget();
    leftPanel->setMaximumWidth(300);
    leftPanel->setMinimumWidth(250);

    QVBoxLayout* leftLayout = new QVBoxLayout(leftPanel);

    // 控制组
    controlGroup = new QGroupBox("抓包控制", leftPanel);
    QVBoxLayout* controlLayout = new QVBoxLayout(controlGroup);

    deviceComboBox = new QComboBox();
    startButton = new QPushButton("开始抓包");
    stopButton = new QPushButton("停止抓包");
    clearButton = new QPushButton("清除统计");

    stopButton->setEnabled(false);

    controlLayout->addWidget(new QLabel("选择网络设备:"));
    controlLayout->addWidget(deviceComboBox);
    controlLayout->addWidget(startButton);
    controlLayout->addWidget(stopButton);
    controlLayout->addWidget(clearButton);

    // 状态组
    statusGroup = new QGroupBox("状态信息", leftPanel);
    QVBoxLayout* statusLayout = new QVBoxLayout(statusGroup);

    statusLabel = new QLabel("状态: 未开始");
    serverLabel = new QLabel("服务器: 未检测");
    playerLabel = new QLabel("玩家: 未检测");

    statusLayout->addWidget(statusLabel);
    statusLayout->addWidget(serverLabel);
    statusLayout->addWidget(playerLabel);

    // 玩家信息组 (新增)
    playerGroup = new QGroupBox("玩家信息", leftPanel);
    QVBoxLayout* playerLayout = new QVBoxLayout(playerGroup);

    playerTable = new QTableWidget(0, 2);
    QStringList playerHeaders = {"uid", "玩家名"};
    playerTable->setHorizontalHeaderLabels(playerHeaders);
    playerTable->horizontalHeader()->setStretchLastSection(true);
    playerTable->setAlternatingRowColors(true);
    playerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    playerTable->setRowCount(20); // 5行数据
    playerTable->setColumnCount(2);

    saveButton = new QPushButton("保存玩家数据");

    playerLayout->addWidget(playerTable);
    playerLayout->addWidget(saveButton);

    // 左侧布局
    leftLayout->addWidget(controlGroup);
    leftLayout->addWidget(statusGroup);
    leftLayout->addWidget(playerGroup);  // 添加玩家信息组
    leftLayout->addStretch();

    // 右侧内容区域
    QWidget* rightPanel = new QWidget();
    QVBoxLayout* rightLayout = new QVBoxLayout(rightPanel);

    // 统计表格组
    statsGroup = new QGroupBox("伤害统计", rightPanel);
    QVBoxLayout* statsLayout = new QVBoxLayout(statsGroup);

    statsTable = new QTableWidget(0, 9);
    QStringList headers = {"玩家ID", "实时DPS", "最大DPS", "总DPS",
                           "总伤害", "普通伤害", "暴击伤害", "幸运伤害", "攻击次数"};
    statsTable->setHorizontalHeaderLabels(headers);
    statsTable->horizontalHeader()->setStretchLastSection(true);
    statsTable->setAlternatingRowColors(true);
    statsTable->setSelectionBehavior(QAbstractItemView::SelectRows);

    statsLayout->addWidget(statsTable);

    // 日志组
    logGroup = new QGroupBox("日志信息", rightPanel);
    QVBoxLayout* logLayout = new QVBoxLayout(logGroup);

    logTextEdit = new QTextEdit();
    logTextEdit->setMaximumHeight(200);
    logTextEdit->setReadOnly(true);
    logTextEdit->setFont(QFont("Consolas", 9));

    logLayout->addWidget(logTextEdit);

    // 右侧布局
    rightLayout->addWidget(statsGroup, 3);
    rightLayout->addWidget(logGroup, 1);

    // 添加到主分割器
    mainSplitter->addWidget(leftPanel);
    mainSplitter->addWidget(rightPanel);
    mainSplitter->setStretchFactor(0, 0);
    mainSplitter->setStretchFactor(1, 1);

    // 主布局
    QHBoxLayout* mainLayout = new QHBoxLayout(centralWidget);
    mainLayout->addWidget(mainSplitter);

    // 连接按钮信号
    connect(startButton, &QPushButton::clicked, this, &MainWindow::onStartCapture);
    connect(stopButton, &QPushButton::clicked, this, &MainWindow::onStopCapture);
    connect(clearButton, &QPushButton::clicked, this, &MainWindow::onClearStats);
    connect(saveButton, &QPushButton::clicked, this, &MainWindow::onSavePlayerData);  // 新增连接

    // 设置窗口属性
    setWindowTitle("DPS计数器 测试版V0.1 -by 宇宙无敌小可爱");
    setMinimumSize(800, 600);
    resize(1200, 800);
}

void MainWindow::setupStatusBar()
{
    deviceStatusLabel = new QLabel("设备: 未选择");
    captureStatusLabel = new QLabel("抓包: 停止");

    statusBar()->addWidget(deviceStatusLabel);
    statusBar()->addPermanentWidget(captureStatusLabel);
}

void MainWindow::onStartCapture()
{
    NewTool->show();
    QRect screenGeometry = QGuiApplication::primaryScreen()->geometry();
    int x = screenGeometry.width() - NewTool->width();
    int y = 0;
    NewTool->move(x, y);
    int deviceIndex = deviceComboBox->currentIndex();
    if (deviceIndex < 0) {
        QMessageBox::warning(this, "警告", "请先选择网络设备！");
        return;
    }

    if (packetCapturer->startCapture(deviceIndex)) {
        logMessage("正在启动抓包...", "info");
    } else {
        QMessageBox::critical(this, "错误", "启动抓包失败！请确保：\n1. 以管理员权限运行\n2. 网络设备可用\n3. 已安装Npcap");
    }
}

void MainWindow::onStopCapture()
{
    packetCapturer->stopCapture();
}

void MainWindow::onClearStats()
{
    packetCapturer->clearStats();
    NewTool->clear();
    updateStatsTable();
}

void MainWindow::onSavePlayerData()
{
    int rowCount = playerTable->rowCount();
    for (int row = 0; row < rowCount; row++) {
        QTableWidgetItem* uidItem = playerTable->item(row, 0);
        QTableWidgetItem* nameItem = playerTable->item(row, 1);
        // Check if items exist and have text
        if (uidItem && nameItem && !uidItem->text().isEmpty() && !nameItem->text().isEmpty()) {
            QString uid = uidItem->text();
            QString name = nameItem->text();
            uidMap[uid] = name;
        }
    }
}

void MainWindow::onCaptureStarted()
{
    isCapturing = true;
    startButton->setEnabled(false);
    stopButton->setEnabled(true);
    deviceComboBox->setEnabled(false);

    statusLabel->setText("状态: 抓包中...");
    captureStatusLabel->setText("抓包: 运行中");
    deviceStatusLabel->setText(QString("设备: %1").arg(deviceComboBox->currentText()));

    logMessage("抓包已启动，正在寻找游戏服务器...", "info");
}

void MainWindow::onCaptureStopped()
{
    isCapturing = false;
    startButton->setEnabled(true);
    stopButton->setEnabled(false);
    deviceComboBox->setEnabled(true);

    statusLabel->setText("状态: 已停止");
    captureStatusLabel->setText("抓包: 停止");
    serverLabel->setText("服务器: 未检测");
    playerLabel->setText("玩家: 未检测");

    logMessage("抓包已停止", "info");
}

void MainWindow::onServerDetected(const QString& server)
{
    serverLabel->setText(QString("服务器: %1").arg(server));
    // logMessage(QString("检测到游戏服务器: %1").arg(server), "info");
}

void MainWindow::onPlayerDetected(quint64 uid)
{
    playerLabel->setText(QString("玩家: %1").arg(uid));
    logMessage(QString("检测到玩家UID: %1").arg(uid), "info");

    // 更新玩家表格
    updatePlayerTable();
}

void MainWindow::onStatsUpdated()
{
    // 延迟更新表格，避免频繁刷新
    QTimer::singleShot(100, this, [this]() {
        updateStatsTable();
        updatePlayerTable();
    });
}

void MainWindow::onErrorOccurred(const QString& error)
{
    logMessage(error, "error");
    QMessageBox::critical(this, "错误", error);
}

void MainWindow::onLogMessage(const QString& message, const QString& level)
{
    logMessage(message, level);
}

void MainWindow::updateDisplay()
{
    // 定期更新显示
    if (isCapturing) {
        updateStatsTable();
        updatePlayerTable();
    }
}

void MainWindow::updateStatsTable()
{
    QJsonObject data = packetCapturer->getStatsData();
    QJsonObject users = data["user"].toObject();

    // 更新表格行数
    statsTable->setRowCount(users.size());

    int row = 0;
    for (auto it = users.begin(); it != users.end(); ++it) {
        QString uid = it.key();
        QJsonObject userStats = it.value().toObject();

        // 提取统计数据
        quint64 realtimeDps = userStats["realtime_dps"].toVariant().toULongLong();
        quint64 maxDps = userStats["realtime_dps_max"].toVariant().toULongLong();
        double totalDps = userStats["total_dps"].toDouble();

        QJsonObject totalDamage = userStats["total_damage"].toObject();
        quint64 total = totalDamage["total"].toVariant().toULongLong();
        quint64 normal = totalDamage["normal"].toVariant().toULongLong();
        quint64 critical = totalDamage["critical"].toVariant().toULongLong();
        quint64 lucky = totalDamage["lucky"].toVariant().toULongLong();

        QJsonObject totalCount = userStats["total_count"].toObject();
        quint32 totalHits = totalCount["total"].toInt();

        // 更新表格
        statsTable->setItem(row, 0, new QTableWidgetItem((uidMap.contains(uid))?uidMap[uid]:uid));
        statsTable->setItem(row, 1, new QTableWidgetItem(QString::number(realtimeDps)));
        statsTable->setItem(row, 2, new QTableWidgetItem(QString::number(maxDps)));
        statsTable->setItem(row, 3, new QTableWidgetItem(QString::number(totalDps, 'f', 1)));
        statsTable->setItem(row, 4, new QTableWidgetItem(QString::number(total)));
        statsTable->setItem(row, 5, new QTableWidgetItem(QString::number(normal)));
        statsTable->setItem(row, 6, new QTableWidgetItem(QString::number(critical)));
        statsTable->setItem(row, 7, new QTableWidgetItem(QString::number(lucky)));
        statsTable->setItem(row, 8, new QTableWidgetItem(QString::number(totalHits)));

        NewTool->Update(row, 0, (uidMap.contains(uid))?uidMap[uid]:uid);
        NewTool->Update(row, 1, QString::number(total));
        NewTool->Update(row, 2, QString::number(totalDps, 'f', 1));
        row++;
    }
}

void MainWindow::updatePlayerTable()
{
    QJsonObject data = packetCapturer->getStatsData();
    QJsonObject users = data["user"].toObject();

    // 清空现有行
    // playerTable->setRowCount(0);

    int row = 0;
    for (auto it = users.begin(); it != users.end(); ++it) {
        QString uid = it.key();
        if(Playerset.contains(uid))
            return;
        Playerset.insert(uid);
        // 添加新行
        playerTable->insertRow(row);

        // 设置UID
        playerTable->setItem(row, 0, new QTableWidgetItem(uid));

        // 设置玩家名（暂时留空，后续可以从游戏数据中获取）
        playerTable->setItem(row, 1, new QTableWidgetItem("未知"));

        row++;
    }
}

void MainWindow::logMessage(const QString& message, const QString& level)
{
    QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
    QString levelStr = level.toUpper();

    QString color;
    if (level == "error") {
        color = "red";
    } else if (level == "warn") {
        color = "orange";
    } else if (level == "debug") {
        color = "gray";
    } else {
        color = "black";
    }

    QString formattedMessage = QString("<span style='color: %1'>[%2] [%3] %4</span>")
                                   .arg(color)
                                   .arg(timestamp)
                                   .arg(levelStr)
                                   .arg(message);

    logTextEdit->append(formattedMessage);

    // 自动滚动到底部
    QTextCursor cursor = logTextEdit->textCursor();
    cursor.movePosition(QTextCursor::End);
    logTextEdit->setTextCursor(cursor);

    // 限制日志行数
    if (logTextEdit->document()->blockCount() > 1000) {
        cursor.movePosition(QTextCursor::Start);
        cursor.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor, 100);
        cursor.removeSelectedText();
    }
}
