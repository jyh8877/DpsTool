#include "uptool.h"
#include "ui_uptool.h"
#include "QDebug.h"
void UpTool::Update(int row,int x,QString context) {
    ui->DPSList->setItem(row, x,new QTableWidgetItem(context));
    ui->DPSList->resizeColumnToContents(x);
}
void UpTool::initList()
{
    // 设置表格的行数和列数
    ui->DPSList->setRowCount(5); // 5行数据
    ui->DPSList->setColumnCount(3);

    ui->DPSList->setHorizontalHeaderLabels(QStringList() << "User" << "total" <<"DPS");
    ui->DPSList->resizeColumnsToContents();
    // ui->DPSList->setEditTriggers(QAbstractItemView::NoEditTriggers); // 禁止编辑表格内容
}
UpTool::UpTool(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::UpTool)
{
    ui->setupUi(this);
    initList();
}
// 处理鼠标按下事件
void UpTool::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        mousePressed = true;
        lastPos = event->globalPos() - frameGeometry().topLeft();  // 获取鼠标按下时的偏移
        event->accept();  // 接受事件，防止传播
    }
}

// 处理鼠标移动事件
void UpTool::mouseMoveEvent(QMouseEvent *event)
{
    if (mousePressed) {
        QPoint newPos = event->globalPos() - lastPos;  // 根据鼠标的位置移动窗口

        // 获取屏幕的可用区域
        QRect screenGeometry = QGuiApplication::primaryScreen()->availableGeometry();  // 获取屏幕可用区域

        // 限制窗口的移动范围，防止超出屏幕
        if (newPos.x() < screenGeometry.left()) {
            newPos.setX(screenGeometry.left());
        } else if (newPos.x() + width() > screenGeometry.right()) {
            newPos.setX(screenGeometry.right() - width());
        }

        if (newPos.y() < screenGeometry.top()) {
            newPos.setY(screenGeometry.top());
        } else if (newPos.y() + height() > screenGeometry.bottom()) {
            newPos.setY(screenGeometry.bottom() - height());
        }

        move(newPos);  // 移动窗口
        event->accept();  // 接受事件，防止传播
    }
}

// 处理鼠标释放事件
void UpTool::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        mousePressed = false;  // 停止拖动
        event->accept();  // 接受事件，防止传播
    }
}
void UpTool::clear()
{
    ui->DPSList->clear();
    ui->DPSList->setHorizontalHeaderLabels(QStringList() << "User" << "total" <<"DPS");
    ui->DPSList->resizeColumnsToContents();
}
UpTool::~UpTool()
{
    delete ui;
}
