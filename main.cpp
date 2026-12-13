#include "media.h"
#include "design.h"
using namespace UiKit;
#include <QtConcurrent>

class Window : public QWidget {
    QLineEdit *iso=new QLineEdit;
    QComboBox *usb=new DrivePicker;
    QPushButton *browse=new QPushButton("Scegli ISO…"), *refresh=new QPushButton("Aggiorna"),
                *check=new QPushButton("Verifica ISO"), *start=new QPushButton("Crea chiavetta…");
    QProgressBar *bar=new QProgressBar;
    QLabel *status=new QLabel, *percent=new QLabel("0 %");
    Options saved;
    QPushButton *settings=new QPushButton("Opzioni avanzate…");
    QWidget *progress=new QWidget;
    void editOptions() {
        QDialog dlg(this);
        dlg.setObjectName("settings");
        dlg.setWindowTitle("Opzioni avanzate");
        dlg.setMinimumWidth(504);
        auto root=new QVBoxLayout(&dlg);
        root->setContentsMargins(22,20,22,20);
        root->setSpacing(12);
        Options draft=saved;
        QList<QCheckBox*> boxes;
        auto section=[&](QString title,QString hint) {
            auto frame=card();
            auto col=new QVBoxLayout(frame);
            col->setContentsMargins(18,14,18,14);
            col->setSpacing(5);
            col->addWidget(label(title,"title"));
            auto info=label(hint);
            info->setWordWrap(true);
            info->setMinimumHeight(info->fontMetrics().lineSpacing()*2+3);
            col->addWidget(info);
            root->addWidget(frame);
            return col;
        };
        auto option=[&](QVBoxLayout *col,QString text,bool &value) {
            auto box=new QCheckBox(text);
            box->setChecked(value);
            connect(box,&QCheckBox::toggled,&dlg,[ptr=&value](bool on){ *ptr=on; });
            boxes.append(box);
            col->addWidget(box);
        };
        auto hw=section("Requisiti di Windows 11","Scegli quali controlli ignorare durante l’avvio da USB. La compatibilità dipende dalla versione di Windows.");
        option(hw,"Ignora TPM 2.0",draft.tpm);
        option(hw,"Ignora Secure Boot",draft.secureBoot);
        option(hw,"Ignora il requisito di 4 GB di RAM",draft.ram);
        auto account=section("Connessione e account","Per creare un account locale senza Internet seleziona entrambe le opzioni e scollega il cavo di rete.");
        option(account,"Configura senza Internet",draft.offline);
        option(account,"Usa un account locale",draft.local);
        auto data=section("Privacy","Queste preferenze si applicano al PC su cui installerai Windows, se l’edizione le supporta.");
        option(data,"Salta le impostazioni rapide",draft.privacy);
        option(data,"Invia solo i dati diagnostici necessari",draft.requiredOnly);
        option(data,"Disattiva l’ID pubblicitario",draft.noAds);
        auto actions=new QHBoxLayout;
        auto reset=new QPushButton("Ripristina");
        auto close=new QPushButton("Annulla");
        auto apply=new QPushButton("Applica");
        reset->setObjectName("link");
        apply->setObjectName("primary");
        apply->setDefault(true);
        actions->addWidget(reset); actions->addStretch();
        actions->addWidget(close);actions->addWidget(apply);
        root->addLayout(actions);
        connect(reset,&QPushButton::clicked,&dlg,[boxes]{for (auto b:boxes) b->setChecked(false);});
        connect(close,&QPushButton::clicked,&dlg,&QDialog::reject);
        connect(apply,&QPushButton::clicked,&dlg,&QDialog::accept);
        if (dlg.exec()==QDialog::Accepted) {
            saved=draft;
            auto n=saved.names().size();
            settings->setText(n?QString("Opzioni avanzate (%1)…").arg(n):"Opzioni avanzate…");
            message({});
        }
    }
    QList<Drive> devices;
    QPushButton *cancel=new QPushButton("Annulla preparazione");
    std::atomic_bool cancelled{false}, preparing{false};
    bool busy=false;

    void message(const QString &text) {
        status->setText(text);
        status->setVisible(!text.isEmpty());
    }
    void updateButtons() {
        check->setEnabled(!busy && !iso->text().isEmpty());
        start->setEnabled(check->isEnabled() && usb->currentIndex()>=0);
        for (QWidget *w:QList<QWidget*>{browse,refresh,usb,iso,settings}) w->setEnabled(!busy);
        usb->setEnabled(!busy && !devices.isEmpty());
        progress->setVisible(busy);
        check->setVisible(!busy);
        start->setVisible(!busy);
    }
    void scan() {
        message({});
        usb->clear();
        devices.clear();
        try {
            devices=drives();
            for (const auto &d:devices) usb->addItem(d.label());
            usb->setPlaceholderText(devices.isEmpty()?"Nessuna chiavetta USB rilevata":"Seleziona la chiavetta");
            usb->setCurrentIndex(-1);
            usb->setEnabled(!devices.isEmpty());
        } catch (QString error) { message(error); }
        updateButtons();
    }
    struct Outcome {
        QString summary, error;
        int percent=0;
    };
    void showVerified(const QString &path,const QString &summary) {
        QDialog dialog(this);
        dialog.setObjectName("settings");
        dialog.setWindowTitle("Verifica ISO");
        dialog.setFixedWidth(480);
        auto layout=new QVBoxLayout(&dialog);
        layout->setContentsMargins(24,22,24,20);
        layout->setSpacing(14);
        auto heading=label("Verifica ISO riuscita","title");
        heading->setStyleSheet("color:#08724f;font-size:20px");
        layout->addWidget(heading);
        auto file=label({});
        file->setText(file->fontMetrics().elidedText(QFileInfo(path).fileName(),Qt::ElideMiddle,386));
        file->setToolTip(path);
        layout->addWidget(file);
        auto details=label(summary,"result");
        details->setWordWrap(true);
        details->setFixedWidth(430);
        layout->addWidget(details);
        auto hint=label("I file necessari per l’installazione UEFI sono presenti. Puoi procedere con la creazione della chiavetta.");
        hint->setWordWrap(true);
        hint->setFixedWidth(430);
        layout->addWidget(hint);
        auto ok=new QPushButton("OK");
        ok->setObjectName("primary");
        ok->setDefault(true);
        connect(ok,&QPushButton::clicked,&dialog,&QDialog::accept);
        layout->addWidget(ok,0,Qt::AlignRight);
        dialog.exec();
    }
    void launch(bool write) {
        if (busy || (write && usb->currentIndex()<0)) return;
        auto path=iso->text();
        Drive d=write ? devices.at(usb->currentIndex()) : Drive{};
        Options options=saved;
        message(write?"Preparazione della chiavetta…":"Verifica dell’ISO…");
        bar->setValue(0);
        cancelled=false;
        preparing=write;
        cancel->setVisible(write);
        cancel->setEnabled(true);
        busy=true;
        updateButtons();
        auto watcher=new QFutureWatcher<Outcome>(this);
        connect(watcher,&QFutureWatcher<Outcome>::finished,this,[this,watcher,write,path] {
            const auto outcome=watcher->result();
            const auto &error=outcome.error;
            watcher->deleteLater();
            busy=false;
            preparing=false;
            cancel->hide();
            if (write) usb->setCurrentIndex(-1);
            updateButtons();
            if (cancelled) {
                message("Preparazione annullata. Nessun dato modificato.");
                bar->setRange(0,100);
                bar->setValue(0);
            } else if (!error.isEmpty()) {
                bar->setRange(0,100);
                bar->setValue(0);
                message(write?"Operazione interrotta":"Verifica ISO non riuscita");
                QMessageBox box(QMessageBox::Critical,"WinUSB","",QMessageBox::Ok,this);
                box.setObjectName("settings");
                box.setTextFormat(Qt::PlainText);
                box.setText(write?"Operazione interrotta":"Verifica ISO non riuscita");
                box.setInformativeText(error);
                box.exec();
            } else {
                bar->setValue(outcome.percent);
                if (write) {
                    message(outcome.summary);
                } else {
                    message("Verifica ISO riuscita · "+outcome.summary);
                    showVerified(path,outcome.summary);
                }
            }
        });
        watcher->setFuture(QtConcurrent::run([this,path,d,write,options]() -> Outcome {
            Outcome outcome;
            auto report=[this,&outcome](QString msg,int pct) {
                // Il risultato finale viaggia con il future, separato dagli aggiornamenti grafici.
                outcome.summary=msg;
                outcome.percent=pct;
                if (pct==100 || pct==0) return;
                if (preparing && cancelled) throw QString("Annullato");
                QMetaObject::invokeMethod(this,[this,msg,pct] {
                    if (!busy || cancelled) return;
                    message(msg);
                    bar->setRange(0,pct<0?0:100);
                    bar->setValue(qMax(0,pct));
                });
            };
            auto confirm=[this,d,path](QString summary) {
                bool accepted=false;
                QMetaObject::invokeMethod(this,[&] {
                    preparing=false;
                    cancel->hide();
                    if (cancelled) return;
                    QInputDialog dlg(this);
                    dlg.setObjectName("settings");
                    dlg.setWindowTitle("Cancella l’intera unità?");
                    dlg.setLabelText(QString("%1\n%2\n\n%3\nTutte le partizioni e i dati saranno eliminati.\n\nPer confermare digita %4")
                       .arg(QFileInfo(path).fileName(),QString(summary).replace(", ",",\n"),d.label(),d.id).toHtmlEscaped().replace("\n","<br>").prepend("<html>").append("</html>"));
                    dlg.setOkButtonText("Cancella e crea");
                    dlg.setCancelButtonText("Annulla");
                    accepted=dlg.exec()==QDialog::Accepted && dlg.textValue()==d.id;
                },Qt::BlockingQueuedConnection);
                return accepted;
            };
            try { createMedia(path,write?&d:nullptr,report,confirm,options); }
            catch (const QString &error) { outcome.error=error; }
            return outcome;
        }));
    }
    void closeEvent(QCloseEvent *e) override {
        if (busy) e->ignore();
        else e->accept();
    }
public:
    Window() {
        setWindowTitle("WinUSB");
        setObjectName("main");
        setStyleSheet(UiKit::style);
        setMinimumWidth(620);
        auto root=new QVBoxLayout(this);
        root->setContentsMargins(0,0,0,0);
        root->setSpacing(0);
        root->setSizeConstraint(QLayout::SetFixedSize);
        root->addWidget(new Banner);
        auto body=new QVBoxLayout;
        body->setContentsMargins(26,22,26,22);
        body->setSpacing(14);
        root->addLayout(body);
        auto panel=card();
        panel->setMinimumWidth(568);
        body->addWidget(panel);
        auto rows=new QGridLayout(panel);
        rows->setContentsMargins(20,18,20,20);
        rows->setHorizontalSpacing(12);
        rows->setVerticalSpacing(10);
        rows->setColumnStretch(0,1);
        auto field=[&](int row,QString kind,QString heading,QWidget *input,QPushButton *action) {
            auto title=new QHBoxLayout;
            title->setSpacing(8);
            auto mark=new QLabel;
            mark->setPixmap(icon(kind).pixmap(22,22));
            title->addWidget(mark);
            title->addWidget(label(heading,"title"));
            title->addStretch();
            rows->addLayout(title,row,0,1,2);
            input->setAccessibleName(heading);
            rows->addWidget(input,row+1,0);
            rows->addWidget(action,row+1,1);
        };
        iso->setReadOnly(true);
        iso->setPlaceholderText("Seleziona un file ISO di Windows");
        iso->setFocusPolicy(Qt::ClickFocus);
        auto pal=iso->palette();
        pal.setColor(QPalette::PlaceholderText,QColor("#61728b"));
        iso->setPalette(pal);
        usb->setPalette(pal);
        usb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        usb->setMinimumContentsLength(22);
        field(0,"disc","Immagine di installazione",iso,browse);
        auto separator=new QFrame;
        separator->setObjectName("line");
        separator->setFixedHeight(1);
        rows->setRowMinimumHeight(2,12);
        rows->addWidget(separator,2,0,1,2);
        refresh->setIcon(icon("refresh"));
        field(3,"usb","Chiavetta USB di destinazione",usb,refresh);
        auto warning=new QHBoxLayout;
        warning->setSpacing(6);
        auto alert=new QLabel;
        alert->setPixmap(icon("warning",QColor("#b96b16")).pixmap(17,17));
        warning->addWidget(alert);
        warning->addWidget(label("La formattazione cancellerà tutti i dati sulla chiavetta.","warning"),1);
        rows->addLayout(warning,5,0,1,2);
        settings->setObjectName("link");
        settings->setIcon(icon("options"));
        settings->setIconSize(QSize(20,20));
        connect(settings,&QPushButton::clicked,this,&Window::editOptions);

        auto meter=new QGridLayout(progress);
        meter->setContentsMargins(0,0,0,0);
        meter->addWidget(label("Avanzamento stimato"),0,0);
        meter->addWidget(percent,0,1,Qt::AlignRight);
        meter->addWidget(bar,1,0,1,2);
        body->addWidget(progress);
        progress->hide();
        bar->setTextVisible(false);
        connect(bar,&QProgressBar::valueChanged,this,[this](int n){
            percent->setText(QString::number(n)+" %");
        });
        bar->setValue(0);
        status->setObjectName("hint");
        status->setTextFormat(Qt::PlainText);
        status->setFixedWidth(568);
        status->setWordWrap(true);
        body->addWidget(status);
        auto actions=new QHBoxLayout;
        actions->setSpacing(10);
        actions->addWidget(settings);
        actions->addStretch();
        actions->addWidget(check);
        actions->addWidget(cancel);
        start->setObjectName("primary");
        actions->addWidget(start);
        body->addLayout(actions);
        cancel->hide();
        connect(cancel,&QPushButton::clicked,this,[this] {
            if (preparing) {
                cancelled=true;
                cancel->setEnabled(false);
                message("Annullamento in corso…");
            }
        });
        start->setDefault(true);
        connect(refresh,&QPushButton::clicked,this,&Window::scan);
        connect(usb,&QComboBox::currentIndexChanged,this,&Window::updateButtons);
        connect(browse,&QPushButton::clicked,this,[this] {
            auto file=QFileDialog::getOpenFileName(this,"Scegli l’ISO di Windows",{},"Immagine ISO (*.iso *.ISO)");
            if (!file.isEmpty()) {
                iso->setText(file);
                iso->setCursorPosition(file.size());
                iso->setToolTip(file);
                message({});
                bar->setValue(0);
                updateButtons();
            }
        });
        connect(check,&QPushButton::clicked,this,[this]{ launch(false); });
        connect(start,&QPushButton::clicked,this,[this]{ launch(true); });
        scan();
        browse->setFocus();
    }
};

int main(int argc,char **argv)
{
    if (argc>1 && QByteArray(argv[1]).startsWith("--")) {
        QCoreApplication app(argc,argv);
        auto args=app.arguments();
        try {
            if (args[1]=="--self-test") { testCopy(); qInfo()<<"OK"; }
            else if (args[1]=="--list-usb") { for (auto d:drives()) qInfo().noquote()<<d.label(); }
            else if (args[1]=="--check-iso" && argc==3)
                createMedia(args[2],nullptr,[](QString msg,int){ qInfo().noquote()<<msg; },{});
            else return 2;
        } catch (QString error) { qCritical().noquote()<<error; return 1; }
        return 0;
    }
    QApplication app(argc,argv);
    Window window;
    window.show();
    return app.exec();
}
