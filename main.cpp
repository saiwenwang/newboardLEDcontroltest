#include "widget.h"
#include <QSurfaceFormat>
#include <QApplication>
#include <QNetworkProxy>
//---------------------------------------------------------------完成
int main(int argc, char *argv[])
{
    // 禁用应用级代理，防止系统代理干扰TCP连接
    QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);

    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);  //启用自动缩放
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);     //高DPI图标支持
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    // 向下取整缩放因子，防止UI溢出屏幕 (150%→1x, 125%→1x, 200%→2x)
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::Floor);
#endif
    QApplication a(argc, argv);
    Widget w;
    w.show();  // 默认大小显示
    return a.exec();
}
