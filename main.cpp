#include <QApplication>
#include <QMessageBox>
#include <QStyleFactory>
#include <QDir>
#include <QDebug>

#include "MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 设置应用程序信息
    app.setApplicationName("Star DPS Calculator");
    app.setApplicationVersion("2.1");
    app.setOrganizationName("宇宙无敌小可爱");
    app.setOrganizationDomain("github.com");

    // 检查管理员权限（Windows）
#ifdef Q_OS_WIN
    // 在Windows上，抓包需要管理员权限
    // 这里可以添加权限检查代码
#endif

    // 设置样式
    app.setStyle(QStyleFactory::create("Fusion"));

    // 应用深色主题（可选）
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(53, 53, 53));
    darkPalette.setColor(QPalette::WindowText, Qt::white);
    darkPalette.setColor(QPalette::Base, QColor(25, 25, 25));
    darkPalette.setColor(QPalette::AlternateBase, QColor(53, 53, 53));
    darkPalette.setColor(QPalette::ToolTipBase, Qt::white);
    darkPalette.setColor(QPalette::ToolTipText, Qt::white);
    darkPalette.setColor(QPalette::Text, Qt::white);
    darkPalette.setColor(QPalette::Button, QColor(53, 53, 53));
    darkPalette.setColor(QPalette::ButtonText, Qt::white);
    darkPalette.setColor(QPalette::BrightText, Qt::red);
    darkPalette.setColor(QPalette::Link, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::Highlight, QColor(42, 130, 218));
    darkPalette.setColor(QPalette::HighlightedText, Qt::black);

    // 注释掉这行如果不想使用深色主题
    // app.setPalette(darkPalette);

    try {
        // 创建主窗口
        MainWindow window;

        // 显示欢迎信息
        QMessageBox::information(&window,
                                 "Welcome to Star DPS Calculator",
                                 "欢迎使用 Star 伤害计算器！\n\n"
                                 "版本: V0.1\n"
                                 "作者: 宇宙无敌小可爱\n\n"
                                 "使用说明:\n"
                                 "1. 选择网络设备\n"
                                 "2. 点击开始抓包\n"
                                 "注意: 需要以管理员权限运行程序！\n"
                                 "当前程序存在丢包现象，正在优化中"
                                 );

        window.show();

        return app.exec();

    } catch (const std::exception& e) {
        QMessageBox::critical(nullptr, "Fatal Error",
                              QString("程序启动失败: %1").arg(e.what()));
        return -1;
    } catch (...) {
        QMessageBox::critical(nullptr, "Fatal Error",
                              "程序启动失败: 未知错误");
        return -1;
    }
}
