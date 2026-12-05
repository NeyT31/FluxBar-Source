#include <QtTest>
#include <QProcess>
#include <QTemporaryDir>
int main(int argc,char **argv) {
    qputenv("QT_FORCE_STDERR_LOGGING","1");
    QCoreApplication app(argc,argv);
    if(argc<2 || argc>3) return 1;
    QTemporaryDir dir;
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    QStringList arguments{"--smoke-test","--config",dir.filePath("settings.json")};
    if(argc==2) arguments<<"-platform"<<"offscreen";
    process.start(QString::fromLocal8Bit(argv[1]),arguments);
    if(!process.waitForStarted(5000) || !process.waitForFinished(20000)) {process.kill(); return 2;}
    const auto output=process.readAll();
    qInfo().noquote()<<output;
    return process.exitStatus()==QProcess::NormalExit && process.exitCode()==0 && output.contains("FLUXBAR_SMOKE qml=clean metrics=ready") ? 0:3;
}
