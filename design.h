#pragma once
#include <QtWidgets>

namespace UiKit {
inline const char *style=R"(
QWidget#main, QDialog#settings, QMessageBox#settings {background:#f4f6fa;}
QLabel, QCheckBox, QLineEdit, QComboBox, QPushButton {font-size:14px;color:#192941;}
QLabel#title {font-size:16px;font-weight:600;}
QLabel#hint {color:#576981;font-size:13px;}
QLabel#warning {color:#88490f;font-size:13px;}
QFrame#card {background:white;border:1px solid #dfe5ef;border-radius:14px;}
QFrame#line {background:#e8ecf3;}
QPushButton {background:white;border:1px solid #ccd5e2;border-radius:8px;
             font-weight:500;min-height:34px;padding:0 14px;}
QPushButton:hover {background:#edf4ff;border-color:#95b5e7;}
QPushButton:pressed {background:#dce9ff;}
QPushButton:disabled {background:#eef1f6;color:#78869b;border-color:#dfe4ec;}
QPushButton#primary {background:#155bc7;color:white;border:1px solid #155bc7;
                      min-height:38px;font-weight:600;padding:0 22px;}
QPushButton#primary:hover {background:#104da9;}
QPushButton#primary:pressed {background:#103e89;}
QPushButton#primary:disabled {background:#d9e3f2;color:#566c8c;border-color:#d9e3f2;}
QPushButton#link {background:transparent;color:#175ab9;border:1px solid transparent;padding:0 4px;}
QPushButton#link:hover {background:#e4edfc;}
QPushButton:focus, QPushButton#link:focus, QComboBox:focus, QLineEdit:focus {border:1px solid #4285ed;}
QLineEdit, QComboBox {background:#f7f9fc;border:1px solid #dfe5ef;min-height:36px;
                      border-radius:8px;padding:0 10px;selection-background-color:#175ab9;selection-color:white;}
QLineEdit {color:#344866;}
QComboBox::drop-down {border:0;width:28px;}
QPushButton#link:disabled {color:#7385a1;}
QComboBox QAbstractItemView {background:white;color:#192941;selection-color:white;selection-background-color:#155bc7;}
QProgressBar {background:#dce5f3;border:0;border-radius:4px;min-height:8px;max-height:8px;}
QProgressBar::chunk {background:#1466de;border-radius:4px;}
QCheckBox {spacing:9px;min-height:24px;}
)";
inline void drawDrive(QPainter &p) {
    p.save();
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#c1d9f9"));
    p.drawRoundedRect(QRectF(25,4,50,42),4,4);
    p.setBrush(QColor("#284879"));
    for (int x:{34,55}) p.drawRoundedRect(QRectF(x,13,11,9),1,1);
    QLinearGradient body(14,32,89,116);
    body.setColorAt(0,QColor("#ffffff"));
    body.setColorAt(1,QColor("#98c5ff"));
    p.setBrush(body);
    p.drawRoundedRect(QRectF(13,32,74,90),16,16);
    p.setBrush(QColor("#265aa4"));
    p.drawRoundedRect(QRectF(24,44,52,66),10,10);
    p.setBrush(QColor("#6af1db"));
    p.drawRoundedRect(QRectF(40,93,20,5),2.5,2.5);
    p.setPen(QPen(Qt::white,4,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.drawLine(50,58,50,80);
    p.drawPolyline(QPolygonF{{40,70},{50,80},{60,70}});
    p.restore();
}
class DrivePicker : public QComboBox {
    void paintEvent(QPaintEvent *event) override {
        QComboBox::paintEvent(event);
        if (!isEnabled()) return;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.translate(width()-17,height()/2);
        p.setPen(QPen(QColor("#405676"),1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-4,-2},{0,2},{4,-2}});
    }
};
class Banner : public QWidget {
public:
    Banner() {setFixedHeight(122);setAccessibleName("WinUSB · Crea una chiavetta di installazione da MacOS X");}
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient g(0,0,width(),height());
        g.setColorAt(0,QColor("#10213e")); g.setColorAt(1,QColor("#154d9f"));
        p.fillRect(rect(),g);
        p.translate(width()-96,61);
        p.setPen(QPen(QColor(160,218,255,42),1.2));
        for (int r:{60,79,98,117}) p.drawEllipse(QPointF(),r,r);
        p.rotate(32); p.scale(.77,.77); p.translate(-50,-63);
        drawDrive(p);
        p.resetTransform();
        auto f=font();
        f.setPixelSize(31);f.setWeight(QFont::Bold);
        p.setFont(f);p.setPen(Qt::white);
        p.drawText(28,53,"WinUSB");
        f.setPixelSize(15);f.setWeight(QFont::Normal);p.setFont(f);
        p.setPen(QColor("#d2e4ff"));
        p.drawText(29,83,"Crea una chiavetta di installazione da MacOS X");
    }
};

inline QIcon icon(QString kind, QColor c=QColor("#1a61c7")) {
    QPixmap pm(48,48);pm.setDevicePixelRatio(2);pm.fill(Qt::transparent);
    QPainter p(&pm);p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(c,1.8,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    if (kind=="disc") {
        p.drawEllipse(QPointF(12,12),9,9);p.drawEllipse(QPointF(12,12),2,2);
        p.drawArc(QRectF(6,6,12,12),95*16,70*16);
        p.drawArc(QRectF(6,6,12,12),275*16,70*16);
    } else if (kind=="usb") {
        p.drawRoundedRect(QRectF(5.5,8,13,14),3,3);
        p.drawRect(QRectF(8,2,8,6));p.drawLine(11,18,13,18);
    } else if (kind=="options") {
        for (int i=0;i<3;i++) {
            int y=5+7*i,x=i==1?15:8;
            p.drawLine(3,y,x-3,y);p.drawLine(x+3,y,21,y);p.drawEllipse(QPointF(x,y),2.5,2.5);
        }
    } else if (kind=="refresh") {
        p.drawArc(QRectF(4,4,16,16),42*16,286*16);
        p.drawPolyline(QPolygonF{{13,7},{19,7},{19,1}});
    } else {
        p.drawPolygon(QPolygonF{{12,3},{22,21},{2,21}});
        p.drawLine(12,10,12,14);p.drawPoint(12,17);
    }
    return QIcon(pm);
}
inline QLabel *label(QString text,QString role="hint") {
    auto l=new QLabel(text);l->setObjectName(role);l->setTextFormat(Qt::PlainText);return l;
}
inline QFrame *card() {
    auto c=new QFrame;c->setObjectName("card");return c;
}
}
