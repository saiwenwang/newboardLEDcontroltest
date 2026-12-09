#ifndef PLUSE_H
#define PLUSE_H

#include <QWidget>

namespace Ui {
class pluse;
}

class pluse : public QWidget
{
    Q_OBJECT

public:
    explicit pluse(QWidget *parent = nullptr);
    ~pluse();

private:
    Ui::pluse *ui;
};

#endif // PLUSE_H
