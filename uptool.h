#ifndef UPTOOL_H
#define UPTOOL_H

#include <QDialog>
#include <QMouseEvent>
#include <QTime>
// extern QMap<QString,long int> DpsMap;
// extern QMap<QString,QString> NameMap;
namespace Ui {

class UpTool;
}

class UpTool : public QDialog
{
    Q_OBJECT
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
public:
    explicit UpTool(QWidget *parent = nullptr);
    ~UpTool();
    void initList();
    void Update(int row,int x,QString context) ;
    void clear();

private:
    Ui::UpTool *ui;
    bool mousePressed;  // 用于标记鼠标是否被按下
    QPoint lastPos;     // 用于记录鼠标按下时的位置
    QTime startTime;
};

#endif // UPTOOL_H
