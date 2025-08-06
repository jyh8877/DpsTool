/********************************************************************************
** Form generated from reading UI file 'uptool.ui'
**
** Created by: Qt User Interface Compiler version 6.8.3
**
** WARNING! All changes made in this file will be lost when recompiling UI file!
********************************************************************************/

#ifndef UI_UPTOOL_H
#define UI_UPTOOL_H

#include <QtCore/QVariant>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QTableWidget>

QT_BEGIN_NAMESPACE

class Ui_UpTool
{
public:
    QTableWidget *DPSList;

    void setupUi(QDialog *UpTool)
    {
        if (UpTool->objectName().isEmpty())
            UpTool->setObjectName("UpTool");
        UpTool->resize(298, 244);
        DPSList = new QTableWidget(UpTool);
        DPSList->setObjectName("DPSList");
        DPSList->setGeometry(QRect(30, 20, 231, 191));

        retranslateUi(UpTool);

        QMetaObject::connectSlotsByName(UpTool);
    } // setupUi

    void retranslateUi(QDialog *UpTool)
    {
        UpTool->setWindowTitle(QCoreApplication::translate("UpTool", "Dialog", nullptr));
    } // retranslateUi

};

namespace Ui {
    class UpTool: public Ui_UpTool {};
} // namespace Ui

QT_END_NAMESPACE

#endif // UI_UPTOOL_H
