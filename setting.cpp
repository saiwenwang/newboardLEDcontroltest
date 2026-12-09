#include "setting.h"
#include "ui_setting.h"
#include <QCheckBox>
#include <QDebug>
#include <QMessageBox>
setting::setting(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::setting)
{
    ui->setupUi(this);
}


setting::~setting()
{
    delete ui;
}

void setting::on_pb_setting_confirm_clicked()
{
    static const QStringList presetValues = {
        "235", "254", "265", "275", "295", "310", "325", "340", "365", "385",
        "395", "405", "420", "450", "470", "490", "520", "560", "590", "620",
        "660", "740", "850", "940"
    };

    QStringList waveOnlyList; // 纯波长，如 "235"
    QStringList maxList;      // 输入框值
    int ledIndex = 1;

    // 1. 验证数量 (保持不变)
    int checkedCount = 0;
    for (int i = 1; i <= 24; ++i) {
        QCheckBox *ck = this->findChild<QCheckBox*>(QString("cb_setting_%1").arg(i));
        if (ck && ck->isChecked()) checkedCount++;
    }
    if (checkedCount != 10) {
        QMessageBox::warning(this, "数量错误", QString("必须勾选 10 个，当前选了 %1 个").arg(checkedCount));
        return;
    }

    // 2. 提取数据
    for (int i = 1; i <= 24; ++i) {
        QCheckBox *ck = this->findChild<QCheckBox*>(QString("cb_setting_%1").arg(i));
        if (ck && ck->isChecked() && ledIndex <= 10) {
            QLineEdit *leSetting = this->findChild<QLineEdit*>(QString("le_setting_led%1").arg(ledIndex));
            if (leSetting) {
                QString maxVal = leSetting->text().trimmed();
                if (maxVal.isEmpty()) {
                    QMessageBox::warning(this, "未填满", QString("请输入第 %1 个输入框的值").arg(ledIndex));
                    return;
                }
                waveOnlyList << presetValues.value(i - 1); // 存入纯数字 "235"
                maxList << maxVal;
                ledIndex++;
            }
        }
    }

    // 3. 发送
    if (waveOnlyList.size() == 10) {
        emit dataConfirmed(waveOnlyList, maxList);
        this->close();
    }
}

void setting::on_pb_setting_cancel_clicked()
{
    this->close();
}

