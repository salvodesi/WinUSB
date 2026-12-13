#include "media.h"
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>
#include <sys/mount.h>

QStringList Options::names() const
{
    QStringList result;
    if (tpm) result<<"TPM 2.0";
    if (secureBoot) result<<"Secure Boot";
    if (ram) result<<"RAM minima";
    if (offline) result<<"configurazione offline";
    if (local) result<<"account locale";
    if (privacy) result<<"impostazioni rapide disattivate";
    if (requiredOnly) result<<"diagnostica minima";
    if (noAds) result<<"ID pubblicitario disattivato";
    return result;
}

namespace {
// Le percentuali di wimlib sono relative alla singola fase.
Report interval(Report report, int first, int last)
{
    return [=](QString label,int pct) {
        report(label,first+(last-first)*qBound(0,pct,100)/100);
    };
}

const QString disk = "/usr/sbin/diskutil", hd = "/usr/bin/hdiutil";
constexpr qint64 MiB = 1048576, fatMax = 4096*MiB-1;
[[noreturn]] void fail(const QString &s) { throw s; }

QByteArray run(const QString &exe, QStringList args, int timeout=30000, Report progress={}, QString phase={})
{
    QProcess p;
    p.start(exe,args,QIODevice::ReadOnly);
    if (!p.waitForStarted()) fail(exe+" • "+p.errorString());
    if (progress) {
        // wimlib scrive aggiornamenti sulla stessa riga. Mantieni solo l'ultimo valore.
        static const QRegularExpression percent(R"((\d{1,3})%)");
        int value=-1;
        try {
            while (p.state()!=QProcess::NotRunning) {
                p.waitForFinished(350);
                auto matches=percent.globalMatch(QString::fromUtf8(p.readAllStandardOutput()));
                while (matches.hasNext()) value=qBound(0,matches.next().captured(1).toInt(),100);
                progress(phase,value);
            }
        } catch (...) {
            p.kill();
            p.waitForFinished();
            throw;
        }
    } else if (!p.waitForFinished(timeout)) {
        p.kill();
        p.waitForFinished();
        fail("Tempo scaduto • "+exe);
    }
    auto out=p.readAllStandardOutput();
    if (p.exitStatus()!=QProcess::NormalExit || p.exitCode()!=0)
        fail(QFileInfo(exe).fileName()+" • "+QString::fromUtf8(p.readAllStandardError()+out).trimmed().right(900));
    return out;
}

// Legge solo le proprietà al primo livello del dizionario di diskutil.
QMap<QString,QString> info(QString id)
{
    QXmlStreamReader xml(run(disk,{"info","-plist",id}));
    QMap<QString,QString> result;
    if (!xml.readNextStartElement() || xml.name()!=u"plist" ||
        !xml.readNextStartElement() || xml.name()!=u"dict") fail("Risposta diskutil non valida");
    while (xml.readNextStartElement()) {
        auto key=xml.readElementText();
        if (!xml.readNextStartElement()) fail("Proprietà disco incompleta");
        auto type=xml.name().toString();
        result[key]=(type=="true" || type=="false") ? type :
                    xml.readElementText(QXmlStreamReader::SkipChildElements);
        if (type=="true" || type=="false") xml.skipCurrentElement();
    }
    if (xml.hasError()) fail(xml.errorString());
    return result;
}

quint64 registryId(QString id)
{
    auto obj=IOServiceGetMatchingService(kIOMainPortDefault,
                                         IOBSDNameMatching(kIOMainPortDefault,0,id.toUtf8().constData()));
    uint64_t value=0;
    if (obj) {
        IORegistryEntryGetRegistryEntryID(obj,&value);
        IOObjectRelease(obj);
    }
    return value;
}

void checkDrive(const Drive &expected)
{
    for (const auto &d: drives())
        if (d.id==expected.id && d.registry==expected.registry && d.path==expected.path &&
            d.size==expected.size && d.name==expected.name) return;
    fail("La chiavetta è cambiata o è stata scollegata. Aggiorna l’elenco.");
}

struct Image {
    QTemporaryDir dir;
    bool attached=false;
    void detach() {
        if (attached) {
            run(hd,{"detach",dir.path()},60000);
            attached=false;
        }
    }
    ~Image() {
        try { detach(); }
        catch (...) { dir.setAutoRemove(false); }
    }
};
struct Plan {
    QStringList files;
    QString split, tool, arch;
    qint64 bytes=0;
};

Plan inspect(QString root)
{
    Plan plan;
    QSet<QString> paths;
    QDirIterator it(root,QDir::Files|QDir::Dirs|QDir::Hidden|QDir::System|QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        auto f=it.fileInfo();
        QString rel=QDir(root).relativeFilePath(f.filePath()), key=rel.toLower();
        if (f.isSymLink() || !f.isReadable() || (!f.isFile() && !f.isDir()) ||
            rel.startsWith("../") || paths.contains(key))
            fail("Elemento ISO non valido • "+rel);
        if (f.isDir()) continue;
        paths.insert(key);
        plan.bytes+=f.size();
        if (f.size()>fatMax) {
            if (key!="sources/install.wim" && key!="sources/install.esd") fail("File troppo grande per FAT32 • "+rel);
            plan.split=rel;
        } else plan.files.append(rel);
    }
    if (paths.contains("efi/boot/bootx64.efi")) plan.arch="x64";
    else if (paths.contains("efi/boot/bootaa64.efi")) plan.arch="ARM64";
    if (plan.arch.isEmpty() || !paths.contains("sources/boot.wim") ||
        !(paths.contains("sources/install.wim") || paths.contains("sources/install.esd") ||
          paths.contains("sources/install.swm")))
        fail("Mancano i file di avvio UEFI o l’immagine di installazione Windows.");
    if (!plan.split.isEmpty()) {
        for (const auto &path:paths)
            if (path.startsWith("sources/install") && path.endsWith(".swm"))
                fail("Immagini di installazione in conflitto.");
        plan.tool=QStandardPaths::findExecutable("wimlib-imagex",{"/opt/homebrew/bin","/usr/local/bin","/opt/local/bin"});
        if (plan.tool.isEmpty()) fail("Per dividere l’immagine esegui nel Terminale  brew install wimlib");
        run(plan.tool,{"info",root+"/"+plan.split});
    }
    return plan;
}

void configureSetup(Plan &plan, const Options &options, const QString &stage)
{
    if (options.names().isEmpty()) return;
    const QString file="autounattend.xml";
    if (plan.files.contains(file,Qt::CaseInsensitive) ||
        plan.files.contains("unattend.xml",Qt::CaseInsensitive))
        fail("L’ISO include già un file di risposta. Deseleziona le opzioni di Windows Setup.");
    QByteArray data;
    QXmlStreamWriter xml(&data);
    xml.setAutoFormatting(true);
    xml.writeStartDocument();
    xml.writeStartElement("unattend");
    xml.writeDefaultNamespace("urn:schemas-microsoft-com:unattend");
    const QString wcm="http://schemas.microsoft.com/WMIConfig/2002/State";
    xml.writeNamespace(wcm,"wcm");
    auto component=[&](QString pass,QString name) {
        xml.writeStartElement("settings");
        xml.writeAttribute("pass",pass);
        xml.writeStartElement("component");
        xml.writeAttribute("name","Microsoft-Windows-"+name);
        xml.writeAttribute("processorArchitecture",plan.arch=="ARM64"?"arm64":"amd64");
        xml.writeAttribute("publicKeyToken","31bf3856ad364e35");
        xml.writeAttribute("language","neutral");
        xml.writeAttribute("versionScope","nonSxS");
    };
    auto endComponent=[&] {
        xml.writeEndElement(); // component
        xml.writeEndElement(); // settings
    };
    auto commands=[&](const QStringList &items) {
        xml.writeStartElement("RunSynchronous");
        int order=0;
        for (const auto &item:items) {
            xml.writeStartElement("RunSynchronousCommand");
            xml.writeAttribute(wcm,"action","add");
            xml.writeTextElement("Order",QString::number(++order));
            xml.writeTextElement("Path",item);
            xml.writeEndElement();
        }
        xml.writeEndElement();
        endComponent();
    };
    auto dword=[](QString path,QString key) {
        return QStringLiteral("reg.exe add HKLM\\%1 /v %2 /t REG_DWORD /d 1 /f").arg(path,key);
    };
    if (options.tpm || options.secureBoot || options.ram) {
        component("windowsPE","Setup");
        QStringList items;
        const QString lab="SYSTEM\\Setup\\LabConfig";
        if (options.tpm) items<<dword(lab,"BypassTPMCheck");
        if (options.secureBoot) items<<dword(lab,"BypassSecureBootCheck");
        if (options.ram) items<<dword(lab,"BypassRAMCheck");
        commands(items);
    }
    if (options.offline || options.local || options.requiredOnly || options.noAds) {
        component("specialize","Deployment");
        QStringList items;
        if (options.offline || options.local)
            items<<dword("SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OOBE","BypassNRO");
        if (options.requiredOnly)
            items<<dword("SOFTWARE\\Policies\\Microsoft\\Windows\\DataCollection","AllowTelemetry");
        if (options.noAds)
            items<<dword("SOFTWARE\\Policies\\Microsoft\\Windows\\AdvertisingInfo","DisabledByGroupPolicy");
        commands(items);
    }
    if (options.offline || options.local || options.privacy) {
        component("oobeSystem","Shell-Setup");
        xml.writeStartElement("OOBE");
        if (options.local) xml.writeTextElement("HideOnlineAccountScreens","true");
        if (options.offline) xml.writeTextElement("HideWirelessSetupInOOBE","true");
        if (options.privacy) xml.writeTextElement("ProtectYourPC","3");
        xml.writeEndElement();
        endComponent();
    }
    xml.writeEndDocument();
    QFile out(stage+"/"+file);
    if (xml.hasError() || !out.open(QIODevice::WriteOnly|QIODevice::NewOnly) ||
        out.write(data)!=data.size() || !out.flush()) fail("Errore di scrittura di autounattend.xml");
    plan.files.append(file);
    plan.bytes+=data.size();
}

// Prepara le parti prima di cancellare la USB, anche per WIM solidi ed ESD.
void prepare(Plan &plan,QString root,QString temp,Report report)
{
    if (plan.split.isEmpty()) return;
    auto source=root+"/"+plan.split;
    auto folder=temp+"/"+QFileInfo(plan.split).path();
    if (!QDir().mkpath(folder)) fail("Impossibile creare la cartella di lavoro.");
    auto requireSpace=[&](qint64 bytes) {
        if (QStorageInfo(temp).bytesAvailable()<bytes+512*MiB)
            fail("Spazio temporaneo insufficiente sul Mac. Libera spazio e riprova.");
    };
    auto split=[&](QString input,int from) {
        requireSpace(QFileInfo(input).size());
        report("Preparazione dei file SWM sul Mac…",-1);
        run(plan.tool,{"split",input,folder+"/install.swm","3800","--check"},-1,interval(report,from,100),"Suddivisione dell’immagine Windows…");
    };
    try { split(source,0); }
    catch (QString error) {
        if (!error.contains("solid",Qt::CaseInsensitive) && !error.contains("error code 68")) throw;
        report("Conversione dell’immagine compressa. Può richiedere diversi minuti…",-1);
        requireSpace(QFileInfo(source).size()*2);
        auto converted=temp+"/converted.wim";
        run(plan.tool,{"export",source,"all",converted,"--compress=LZX","--threads=4"},-1,interval(report,0,75),"Conversione dell’immagine Windows…");
        split(converted,75);
        QFile::remove(converted);
    }
    plan.bytes-=QFileInfo(source).size();
    auto parts=QDir(folder).entryInfoList({"install*.swm"},QDir::Files);
    if (parts.isEmpty()) fail("Nessuna parte SWM creata.");
    for (const auto &part:parts) {
        if (!part.size() || part.size()>fatMax) fail("Parte SWM non valida.");
        auto file=QDir(temp).relativeFilePath(part.filePath());
        plan.files.append(file);
        plan.bytes+=part.size();
    }
}

void copyFiles(const Plan &plan,QString root,QString dest,Report report,QString temp={})
{
    auto input=[&](QString file) {
        return (!temp.isEmpty() && QFileInfo::exists(temp+"/"+file) ? temp : root)+"/"+file;
    };
    qint64 done=0;
    QElapsedTimer clock;
    clock.start();
    const auto total=QLocale().formattedDataSize(plan.bytes,2);
    const int copyEnd=plan.split.isEmpty()?96:76;
    QByteArray buf(2*MiB,Qt::Uninitialized);
    for (const QString &file:plan.files) {
        QFile src(input(file)), dst(dest+"/"+file);
        if (!QDir().mkpath(QFileInfo(dst).absolutePath()) || !src.open(QIODevice::ReadOnly) ||
            !dst.open(QIODevice::WriteOnly|QIODevice::NewOnly))
            fail("Impossibile copiare "+file+" • "+src.errorString()+" / "+dst.errorString());
        while (true) {
            auto n=src.read(buf.data(),buf.size());
            if (!n) break;
            if (n<0 || dst.write(buf.constData(),n)!=n) fail("Errore di copia • "+file);
            done+=n;
            if (clock.elapsed()>=100 || done==plan.bytes) {
                report(QString("Copia  ·  %1 di %2  ·  %3").arg(QLocale().formattedDataSize(done,2),total,
                       QFileInfo(file).fileName()),int(copyEnd*done/qMax<qint64>(1,plan.bytes)));
                clock.restart();
            }
        }
        if (!dst.flush() || dst.size()!=src.size()) fail("Copia incompleta • "+file);
    }
    if (!plan.split.isEmpty()) {
        auto folder=QFileInfo(dest+"/"+plan.split).absolutePath();
        report("Verifica dell’immagine suddivisa…",copyEnd);
        run(plan.tool,{"verify",folder+"/install.swm","--ref="+folder+"/install*.swm"},-1,interval(report,copyEnd,96),"Verifica dei file SWM…");
    }
    report("Controllo dei file copiati…",97);
    for (const QString &file:plan.files) {
        QFileInfo f(dest+"/"+file);
        if (!f.isFile() || f.size()!=QFileInfo(input(file)).size()) fail("Verifica fallita • "+file);
    }
}
}

QString Drive::label() const
{
    return name+"  ·  "+QLocale().formattedDataSize(size,1,QLocale::DataSizeSIFormat)+"  ·  "+id;
}

QList<Drive> drives()
{
    auto xml=run(disk,{"list","-plist","external","physical"});
    QXmlStreamReader reader(xml);
    QList<Drive> result;
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement() || reader.name()!=u"key" || reader.readElementText()!="WholeDisks") continue;
        if (!reader.readNextStartElement() || reader.name()!=u"array") break;
        while (reader.readNextStartElement()) {
            auto id=reader.readElementText();
            static const QRegularExpression allowed("^disk[1-9][0-9]*$");
            if (!allowed.match(id).hasMatch()) continue;
            auto m=info(id);
            Drive d{id,m["MediaName"],m["DeviceTreePath"],m["TotalSize"].toLongLong(),registryId(id)};
            if (m["DeviceIdentifier"]==id && m["Internal"]=="false" && m["WholeDisk"]=="true" &&
                m["BusProtocol"]=="USB" && m["VirtualOrPhysical"]=="Physical" &&
                m["RemovableMedia"]=="true" && m["WritableMedia"]=="true" &&
                d.size>0 && d.registry && !d.path.isEmpty()) result.append(d);
        }
        break;
    }
    if (reader.hasError()) fail(reader.errorString());
    return result;
}

void createMedia(QString iso,const Drive *target,Report report,std::function<bool(QString)> confirm,Options options)
{
    int high=0;
    auto notify=report;
    report=[&](QString text,int pct) {
        high=pct==0 ? 0 : qMax(high,pct);
        notify(text,high);
    };
    iso=QFileInfo(iso).canonicalFilePath();
    if (!QFileInfo(iso).isFile() || !iso.endsWith(".iso",Qt::CaseInsensitive)) fail("Seleziona un file ISO.");
    if (target) {
        checkDrive(*target);
        struct statfs fs{};
        if (statfs(QFile::encodeName(iso).constData(),&fs) ||
            info(QString::fromUtf8(fs.f_mntonname))["Internal"]!="true")
            fail("Prima di procedere copia l’ISO sul disco interno del Mac.");
    }
    report("Apertura dell’ISO in sola lettura…",1);
    Image image;
    if (!image.dir.isValid()) fail("Cartella temporanea non disponibile.");
    auto root=image.dir.path();
    run(hd,{"attach","-readonly","-nobrowse","-noautoopen","-mountpoint",root,iso},120000);
    image.attached=true;
    report("Controllo dei file di installazione…",3);
    auto plan=inspect(root);
    QTemporaryDir stage;
    if (!stage.isValid()) fail("Cartella di lavoro non disponibile.");
    configureSetup(plan,options,stage.path());
    const QString extra=options.names().isEmpty()?QString():"\nOpzioni: "+options.names().join(", ");
    QString summary=QString("Windows UEFI %1 · %2%3").arg(plan.arch,QLocale().formattedDataSize(plan.bytes),
                plan.split.isEmpty() ? QString() : QString(" · immagine da dividere"));
    if (!target) { image.detach(); report(summary+extra,100); return; }
    if (target->size<plan.bytes) fail("Chiavetta troppo piccola.");
    const int ready=plan.split.isEmpty()?6:36;
    prepare(plan,root,stage.path(),interval(report,4,ready));
    qint64 needed=plan.bytes+qMax<qint64>(512*MiB,plan.bytes/10);
    if (target->size<needed) fail("Spazio insufficiente. Servono almeno "+QLocale().formattedDataSize(needed));
    summary=QString("Windows UEFI %1 · %2 da copiare").arg(plan.arch,QLocale().formattedDataSize(plan.bytes));
    report("In attesa della conferma…",ready);
    if (!confirm(summary+extra)) { image.detach(); report("Operazione annullata. Nessun dato modificato.",0); return; }
    report("Formattazione FAT32…",ready+1);
    checkDrive(*target);
    run(disk,{"eraseDisk","FAT32","WINSETUP","MBRFormat","/dev/"+target->id},180000);
    auto part=target->id+"s1";
    auto m=info(part);
    QString dest=m["MountPoint"];
    if (m["ParentWholeDisk"]!=target->id || m["DeviceIdentifier"]!=part ||
        m["VolumeName"]!="WINSETUP" || m["FilesystemType"]!="msdos" ||
        !dest.startsWith("/Volumes/") || !QFileInfo(dest).isDir())
        fail("Impossibile confermare il volume FAT32 appena creato.");
    QStorageInfo volume(dest);
    if (!volume.isReady() || volume.device()!=("/dev/"+part).toUtf8() || volume.bytesAvailable()<plan.bytes)
        fail("Volume di destinazione non disponibile o spazio insufficiente.");
    report("Avvio della copia…",ready+4);
    copyFiles(plan,root,dest,interval(report,ready+4,98),stage.path());
    report("Espulsione della chiavetta…",99);
    image.detach();
    if (info(part)["MountPoint"]!=dest) fail("Volume scollegato prima dell’espulsione.");
    run(disk,{"eject","/dev/"+target->id},90000);
    report("Chiavetta pronta ed espulsa. Puoi scollegarla.",100);
}

void testCopy()
{
    QTemporaryDir src,dst;
    if (!src.isValid() || !dst.isValid()) fail("Errore directory temporanee");
    try { inspect(src.path()); fail("Test ISO vuota fallito"); }
    catch (QString e) { if (!e.startsWith("Mancano")) throw; }
    for (QString file:{"EFI/Boot/bootx64.efi","sources/boot.wim","sources/install.esd"}) {
        QFile f(src.filePath(file));
        if (!QDir().mkpath(QFileInfo(f).absolutePath()) || !f.open(QIODevice::WriteOnly) ||
            f.write("test")!=4) fail("Errore test");
    }
    auto plan=inspect(src.path());
    if (plan.arch!="x64" || plan.bytes!=12) fail("Analisi fallita");
    copyFiles(plan,src.path(),dst.path(),[](QString,int){});
    for (QString arch:{"x64","ARM64"}) for (int mask=0;mask<256;++mask) {
        auto trial=plan;
        trial.arch=arch;
        QTemporaryDir stage,usb;
        if (!stage.isValid() || !usb.isValid()) fail("Test temporaneo fallito");
        Options opt{bool(mask&1),bool(mask&2),bool(mask&4),bool(mask&8),bool(mask&16),
                    bool(mask&32),bool(mask&64),bool(mask&128)};
        configureSetup(trial,opt,stage.path());
        copyFiles(trial,src.path(),usb.path(),[](QString,int){},stage.path());
        QFile answer(usb.filePath("autounattend.xml"));
        if (!mask) { if (answer.exists()) fail("Opzioni predefinite"); continue; }
        if (!answer.open(QIODevice::ReadOnly)) fail("File di risposta assente");
        auto data=answer.readAll();
        QXmlStreamReader reader(data);
        while (!reader.atEnd()) reader.readNext();
        if (reader.hasError() || !data.contains(arch=="x64"?"amd64":"arm64") ||
            data.contains("BypassTPMCheck")!=opt.tpm || data.contains("BypassRAMCheck")!=opt.ram ||
            data.contains("BypassSecureBootCheck")!=opt.secureBoot ||
            data.contains("BypassNRO")!=(opt.offline || opt.local) ||
            data.contains("HideOnlineAccountScreens")!=opt.local ||
            data.contains("HideWirelessSetupInOOBE")!=opt.offline ||
            data.contains("<ProtectYourPC>3</ProtectYourPC>")!=opt.privacy ||
            data.contains("AllowTelemetry")!=opt.requiredOnly ||
            data.contains("DisabledByGroupPolicy")!=opt.noAds ||
            data.count("wcm:action=")!=(opt.tpm+opt.secureBoot+opt.ram+(opt.offline || opt.local)+opt.requiredOnly+opt.noAds)) fail("Test personalizzazione fallito");
    }
}
