#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QComboBox>
#include <QPushButton>
#include <QTextEdit>
#include <QLabel>
#include <QGroupBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QStatusBar>
#include <QSplitter>
#include <QHeaderView>
#include <QJsonObject>
#include <QJsonDocument>
#include <QMessageBox>
#include <QFileDialog>
#include <QStandardPaths>
#include "uptool.h"
#include "PacketCapturer.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    UpTool *NewTool;

private slots:
    void onStartCapture();
    void onStopCapture();
    void onClearStats();
    void onSavePlayerData();  // 新增保存槽函数
    void onCaptureStarted();
    void onCaptureStopped();
    void onServerDetected(const QString& server);
    void onPlayerDetected(quint64 uid);
    void onStatsUpdated();
    void onErrorOccurred(const QString& error);
    void onLogMessage(const QString& message, const QString& level);
    void updateDisplay();

private:
    void setupUI();
    void setupStatusBar();
    void updateStatsTable();
    void updatePlayerTable();  // 新增更新玩家表格函数
    void logMessage(const QString& message, const QString& level = "info");

    // UI组件
    QWidget* centralWidget;
    QSplitter* mainSplitter;

    // 控制面板
    QGroupBox* controlGroup;
    QComboBox* deviceComboBox;
    QPushButton* startButton;
    QPushButton* stopButton;
    QPushButton* clearButton;

    // 状态显示
    QGroupBox* statusGroup;
    QLabel* statusLabel;
    QLabel* serverLabel;
    QLabel* playerLabel;

    // 玩家信息表格组
    QGroupBox* playerGroup;
    QTableWidget* playerTable;
    QPushButton* saveButton;

    // 统计表格
    QGroupBox* statsGroup;
    QTableWidget* statsTable;

    // 日志区域
    QGroupBox* logGroup;
    QTextEdit* logTextEdit;

    // 状态栏
    QLabel* deviceStatusLabel;
    QLabel* captureStatusLabel;

    // 核心组件
    PacketCapturer* packetCapturer;
    QTimer* displayTimer;

    // 状态变量
    bool isCapturing;
};

#endif // MAINWINDOW_H
