#ifndef SETTING_H
#define SETTING_H

#include <QWidget>
#include <QString>
#include <QVector>

namespace Ui {
class setting;
}

class setting : public QWidget
{
    Q_OBJECT

public:
    explicit setting(QWidget *parent = nullptr);
    ~setting();

signals:
    void dataConfirmed(QStringList waveOnlyList, QStringList maxList);

private slots:

    void on_pb_setting_confirm_clicked();

    void on_pb_setting_cancel_clicked();

private:
    Ui::setting *ui;


};

#endif // SETTING_H
