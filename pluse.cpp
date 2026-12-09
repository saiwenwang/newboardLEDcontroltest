#include "pluse.h"
#include "ui_pluse.h"

pluse::pluse(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::pluse)
{
    ui->setupUi(this);
}

pluse::~pluse()
{
    delete ui;
}
