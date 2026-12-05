#include <QtTest>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QUuid>
#include "services/ProductivityService.h"

namespace {
QVariantMap consumer(const QString &type,const QString &id={},const QVariantMap &options={}){
    return {{"typeId",type},{"instanceId",id.isEmpty()?type+"-fixture":id},{"enabled",true},{"settings",options}};
}
QVariantList items(const ProductivityService &service,const QString &type,const QVariantMap &options={}){return service.dataFor(type,options)["items"].toList();}
QByteArray read(const QString &path){QFile file(path);return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
bool write(const QString &path,const QByteArray &bytes){QFile file(path);return file.open(QIODevice::WriteOnly)&&file.write(bytes)==bytes.size();}
struct Fixture {
    QTemporaryDir directory;
    QString path=directory.filePath("private/v1.json");
    ProductivityService service{path,nullptr,false};
};
}
class ProductivityTests:public QObject {
    Q_OBJECT
private slots:
    void storePreservesCorruptFutureAndFailedWrites(){
        QTemporaryDir directory;const auto path=directory.filePath("data.json");
        QVERIFY(write(path,"not JSON"));PersonalDataStore corrupt(path);QVERIFY(!corrupt.writable());
        QVERIFY(!corrupt.commit(corrupt.document()));QCOMPARE(read(path),QByteArray("not JSON"));
        QVERIFY(write(path,"{\"version\":99}"));PersonalDataStore future(path);QVERIFY(!future.writable());
        QVERIFY(!future.commit(future.document()));QCOMPARE(read(path),QByteArray("{\"version\":99}"));
        QVERIFY(QFile::remove(path));PersonalDataStore store(path);auto initial=store.document();
        auto candidate=initial;candidate["clipboardPaused"]=true;QVERIFY(store.commit(candidate));const auto persisted=read(path);
        QVERIFY(QFile::rename(path,path+".parked"));QVERIFY(QDir().mkdir(path));
        QVERIFY(!store.commit(initial));QCOMPARE(store.document(),candidate);QCOMPARE(read(path+".parked"),persisted);
        QVERIFY(QDir().rmdir(path));QVERIFY(QFile::rename(path+".parked",path));QVERIFY(store.commit(initial));QCOMPARE(store.document(),initial);
    }
    void clipboardPrivacyUsesProducerFlagsAndOwnerWithoutTouchingClipboard(){
        QVERIFY(ClipboardSystem::permitted({},"C:/Fixture/editor.exe",{}));
        QVERIFY(!ClipboardSystem::permitted({},"",{}));
        QVERIFY(!ClipboardSystem::permitted({{"exclude",true}},"C:/Fixture/editor.exe",{}));
        QVERIFY(!ClipboardSystem::permitted({{"historyAllowed",false}},"C:/Fixture/editor.exe",{}));
        QVERIFY(!ClipboardSystem::permitted({{"cloudAllowed",false}},"C:/Fixture/editor.exe",{}));
        QVERIFY(!ClipboardSystem::permitted({{"invalid",true}},"C:/Fixture/editor.exe",{}));
        QVERIFY(!ClipboardSystem::permitted({},"C:/Fixture/Secret.exe",{"secret.EXE"}));
        QVERIFY(!ClipboardSystem::permitted({},"C:/Fixture/editor.exe",{"c:/fixture/EDITOR.exe"}));
        QVERIFY(ClipboardSystem::permitted({{"historyAllowed",true}},"C:/Fixture/editor.exe",{"other.exe"}));
    }
    void persistedImagesAreValidatedBeforePresentation(){
        QTemporaryDir directory;const auto path=directory.filePath("data.json");PersonalDataStore store(path);
        auto candidate=store.document();QJsonObject row{{"id",QUuid::createUuid().toString(QUuid::WithoutBraces)},{"created",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},{"pinned",false},{"kind","image"},{"png","not base64"}};
        candidate["clipboard"]=QJsonArray{row};QVERIFY(!store.commit(candidate));
        row["png"]=QString::fromLatin1(QByteArray("not a PNG").toBase64());candidate["clipboard"]=QJsonArray{row};QVERIFY(!store.commit(candidate));
        QImage oversized(4097,1,QImage::Format_RGB32);oversized.fill(Qt::black);QByteArray png;QBuffer output(&png);QVERIFY(output.open(QIODevice::WriteOnly));QVERIFY(oversized.save(&output,"PNG"));
        row["png"]=QString::fromLatin1(png.toBase64());candidate["clipboard"]=QJsonArray{row};QVERIFY(!store.commit(candidate));
        QVERIFY(write(path,QJsonDocument(candidate).toJson()));const auto original=read(path);PersonalDataStore corrupt(path);QVERIFY(!corrupt.writable());
        ProductivityService service(path,nullptr,false);service.configure({consumer("clipboard")});QCOMPARE(items(service,"clipboard").size(),0);QCOMPARE(read(path),original);
    }
    void clipboardDemandPauseSearchDeduplicateAndPersistence(){
        Fixture f;QVERIFY(!f.service.ingestClipboard({{"kind","text"},{"text","fixture alpha"}}));
        f.service.configure({consumer("clipboard")});QCOMPARE(items(f.service,"clipboard").size(),0);
        QVERIFY(f.service.ingestClipboard({{"kind","text"},{"text","fixture alpha"}}));
        const auto id=items(f.service,"clipboard").first().toMap()["id"].toString();
        QVERIFY(f.service.pinClipboard(id,true));QVERIFY(f.service.ingestClipboard({{"kind","text"},{"text","fixture alpha"}}));
        QCOMPARE(items(f.service,"clipboard").size(),1);QCOMPARE(items(f.service,"clipboard").first().toMap()["id"].toString(),id);
        QVERIFY(items(f.service,"clipboard").first().toMap()["pinned"].toBool());
        QCOMPARE(items(f.service,"clipboard",{{"query","ALPHA"}}).size(),1);QCOMPARE(items(f.service,"clipboard",{{"query","missing"}}).size(),0);
        QVERIFY(f.service.setClipboardPaused(true));QVERIFY(!f.service.ingestClipboard({{"kind","text"},{"text","ignored fixture"}}));
        QVERIFY(f.service.setClipboardPaused(false));QVERIFY(f.service.ingestClipboard({{"kind","text"},{"text","fixture beta"}}));
        ProductivityService restored(f.path,nullptr,false);restored.configure({consumer("clipboard")});QCOMPARE(items(restored,"clipboard").size(),2);
        QCOMPARE(f.service.dataFor("clipboard",{},"foreign-instance")["items"].toList().size(),0);
        f.service.configure({});QVERIFY(!f.service.ingestClipboard({{"kind","text"},{"text","disabled fixture"}}));QVERIFY(!f.service.copyClipboard(id));QCOMPARE(items(f.service,"clipboard").size(),0);
        f.service.configure({consumer("clipboard")});QVERIFY(f.service.removeClipboard(id));QVERIFY(f.service.clearClipboard());QCOMPARE(items(f.service,"clipboard").size(),0);
    }
    void clipboardBoundsPinnedCapacityImagesAndRetention(){
        Fixture f;f.service.configure({consumer("clipboard",{},{{"maxEntries",10},{"retentionDays",1}})});
        for(int i=0;i<10;++i){const auto text=QString("fixture %1").arg(i);QVERIFY(f.service.ingestClipboard({{"kind","text"},{"text",text}}));QString id;for(const auto &value:items(f.service,"clipboard"))if(value.toMap()["text"]==text)id=value.toMap()["id"].toString();QVERIFY(!id.isEmpty());QVERIFY(f.service.pinClipboard(id,true));}
        const auto before=read(f.path);QVERIFY(!f.service.ingestClipboard({{"kind","text"},{"text","fixture overflow"}}));QCOMPARE(read(f.path),before);QCOMPARE(items(f.service,"clipboard").size(),10);
        QVERIFY(!f.service.ingestClipboard({{"kind","text"},{"text",QString(300000,'x')}}));
        QVERIFY(f.service.clearClipboard());QImage image(20,20,QImage::Format_RGB32);image.fill(Qt::green);QByteArray png;QBuffer output(&png);QVERIFY(output.open(QIODevice::WriteOnly));QVERIFY(image.save(&output,"PNG"));
        QVERIFY(f.service.ingestClipboard({{"kind","image"},{"png",png}}));QVERIFY(items(f.service,"clipboard").first().toMap()["imageSource"].toString().startsWith("data:image/png;base64,"));
        QVERIFY(!f.service.ingestClipboard({{"kind","image"},{"png",QByteArray("not an image")}}));
        PersonalDataStore store(f.path);auto document=store.document();auto rows=document["clipboard"].toArray();auto old=rows.first().toObject();old["created"]=QDateTime::currentDateTimeUtc().addDays(-2).toString(Qt::ISODateWithMs);old["pinned"]=true;rows[0]=old;document["clipboard"]=rows;QVERIFY(store.commit(document));
        ProductivityService restored(f.path,nullptr,false);restored.configure({consumer("clipboard",{},{{"retentionDays",1}})});QCOMPARE(items(restored,"clipboard").size(),0);
    }
    void notesAutosaveSearchPinAndFailureKeepDraft(){
        Fixture f;f.service.configure({consumer("notes")});const auto id=f.service.createNote("fixture original");QVERIFY(!id.isEmpty());
        QVERIFY(f.service.updateNote(id,"fixture edited"));QVERIFY(f.service.snapshot()["pendingNotes"].toBool());
        QTRY_VERIFY(!f.service.snapshot()["pendingNotes"].toBool());
        QVERIFY(f.service.pinNote(id,true));QCOMPARE(items(f.service,"notes",{{"pinnedOnly",true},{"query","EDITED"}}).size(),1);
        ProductivityService restored(f.path,nullptr,false);restored.configure({consumer("notes")});QCOMPARE(items(restored,"notes").first().toMap()["text"].toString(),QString("fixture edited"));
        const auto saved=read(f.path);QVERIFY(QFile::rename(f.path,f.path+".parked"));QVERIFY(QDir().mkdir(f.path));
        QVERIFY(f.service.updateNote(id,"fixture unsaved"));QVERIFY(!f.service.flushNotes());QVERIFY(f.service.snapshot()["pendingNotes"].toBool());
        QCOMPARE(items(f.service,"notes").first().toMap()["text"].toString(),QString("fixture unsaved"));QCOMPARE(read(f.path+".parked"),saved);
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(f.path+".parked",f.path));QVERIFY(f.service.flushNotes());QVERIFY(!f.service.snapshot()["pendingNotes"].toBool());
        QVERIFY(!f.service.updateNote(id,QString(64001,'x')));QVERIFY(f.service.removeNote(id));QCOMPARE(items(f.service,"notes").size(),0);
    }
    void disablingNotesFlushesThePendingDraft(){
        Fixture f;f.service.configure({consumer("notes")});const auto id=f.service.createNote();QVERIFY(!id.isEmpty());QVERIFY(f.service.updateNote(id,"fixture on disable"));
        f.service.configure({});QVERIFY(!f.service.snapshot()["pendingNotes"].toBool());QVERIFY(!f.service.active());
        PersonalDataStore restored(f.path);QCOMPARE(restored.document()["notes"].toArray().first().toObject()["text"].toString(),QString("fixture on disable"));
        QVERIFY(!f.service.updateNote(id,"disabled edit"));
    }
    void presentationMetadataDoesNotPublishOrRewritePrivateState(){
        Fixture f;auto note=consumer("notes","note-fixture"),timer=consumer("focus","timer-fixture",{{"durationSeconds",1}});
        f.service.configure({note,timer});const auto id=f.service.createNote("fixture unchanged");QVERIFY(!id.isEmpty());
        const auto original=read(f.path);QSignalSpy changes(&f.service,&ProductivityService::changed);
        for(int i=0;i<60;++i){
            note["width"]=200+i;note["height"]=300+i;note["name"]=QString("fixture label %1").arg(i);note["order"]=i;
            timer["desktop"]=QVariantMap{{"x",i},{"y",i*2}};timer["zone"]=i%2?"desktop":"bottom.left";
            f.service.configure(i%2?QVariantList{note,timer}:QVariantList{timer,note});
        }
        QCOMPARE(changes.count(),0);QCOMPARE(read(f.path),original);QCOMPARE(items(f.service,"notes").first().toMap()["id"].toString(),id);
    }
    void repeatedConfigureCannotPostponeARunningTimer(){
        Fixture f;auto row=consumer("focus","short",{{"durationSeconds",1}});f.service.configure({row});
        QSignalSpy events(&f.service,&ProductivityService::eventReady);QVERIFY(f.service.startFocus("short","countdown"));
        QElapsedTimer clock;clock.start();int width=100;
        while(clock.elapsed()<2000&&events.isEmpty()){
            row["width"]=++width;row["name"]=QString("fixture preview %1").arg(width);f.service.configure({row});QTest::qWait(35);
        }
        QCOMPARE(events.count(),1);QCOMPARE(f.service.dataFor("focus",{},"short")["status"].toString(),QString("finished"));
    }
    void countdownFinishesOnceAndIndependentStopwatchPausesOnDisable(){
        Fixture f;f.service.configure({consumer("focus","short",{{"durationSeconds",1}}),consumer("focus","watch")});QSignalSpy events(&f.service,&ProductivityService::eventReady);
        QVERIFY(f.service.startFocus("short","countdown"));QVERIFY(f.service.startFocus("watch","stopwatch"));QVERIFY(f.service.active());
        QTest::qWait(1100);f.service.processTime();QCOMPARE(f.service.dataFor("focus",{},"short")["status"].toString(),QString("finished"));QCOMPARE(events.count(),1);
        f.service.processTime();QCOMPARE(events.count(),1);QVERIFY(f.service.dataFor("focus",{},"watch")["elapsedSeconds"].toLongLong()>=1);
        const auto firstEvent=events.first().first().toMap()["id"].toString();QVERIFY(f.service.startFocus("short","countdown"));QTest::qWait(1100);f.service.processTime();QCOMPARE(events.count(),2);QVERIFY(events.last().first().toMap()["id"].toString()!=firstEvent);
        QVERIFY(f.service.pauseFocus("watch"));const auto paused=f.service.dataFor("focus",{},"watch")["elapsedSeconds"].toLongLong();QTest::qWait(40);QCOMPARE(f.service.dataFor("focus",{},"watch")["elapsedSeconds"].toLongLong(),paused);
        QVERIFY(f.service.startFocus("watch","stopwatch"));f.service.configure({});QVERIFY(!f.service.active());QCOMPARE(f.service.dataFor("focus",{},"watch")["state"].toString(),QString("disabled"));
        PersonalDataStore pausedStore(f.path);QCOMPARE(pausedStore.document()["focus"].toObject()["watch"].toObject()["status"].toString(),QString("paused"));
        QVERIFY(!f.service.startFocus("watch","stopwatch"));
        ProductivityService restored(f.path,nullptr,false);QSignalSpy restoredEvents(&restored,&ProductivityService::eventReady);restored.configure({consumer("focus","short")});restored.processTime();QCOMPARE(restoredEvents.count(),0);
    }
    void failedTimerCompletionRetriesWithoutDuplicateEvent(){
        Fixture f;f.service.configure({consumer("focus","short",{{"durationSeconds",1}})});QSignalSpy events(&f.service,&ProductivityService::eventReady);QVERIFY(f.service.startFocus("short","countdown"));
        QVERIFY(QFile::rename(f.path,f.path+".parked"));QVERIFY(QDir().mkdir(f.path));QTest::qWait(1100);f.service.processTime();QCOMPARE(events.count(),0);QCOMPARE(f.service.dataFor("focus",{},"short")["status"].toString(),QString("running"));
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(f.path+".parked",f.path));f.service.processTime();QCOMPARE(events.count(),1);f.service.processTime();QCOMPARE(events.count(),1);
    }
    void plannerReminderRecurrenceAndAtomicImport(){
        Fixture f;f.service.configure({consumer("planner",{},{{"reminderMinutes",0}})});QSignalSpy events(&f.service,&ProductivityService::eventReady);
        const auto due=QDateTime::currentDateTimeUtc().addSecs(-10).toString(Qt::ISODateWithMs);const auto id=f.service.addTask("fixture task",due,2,"daily");QVERIFY(!id.isEmpty());
        f.service.processTime();QCOMPARE(events.count(),1);f.service.processTime();QCOMPARE(events.count(),1);
        QVERIFY(f.service.completeTask(id));const auto next=items(f.service,"planner").first().toMap();QVERIFY(!next["completed"].toBool());QVERIFY(QDateTime::fromString(next["due"].toString(),Qt::ISODateWithMs)>QDateTime::currentDateTimeUtc());
        QVERIFY(f.service.updateTask(id,{{"title","fixture updated"},{"priority",0}}));
        const auto exported=f.service.exportPlanner();QVERIFY(exported.contains("FluxBarPlanner"));const auto before=read(f.path);
        auto imported=QJsonDocument::fromJson(exported.toUtf8()).object();auto rows=imported["tasks"].toArray();auto invalid=rows.first().toObject();invalid["id"]=QUuid::createUuid().toString(QUuid::WithoutBraces);invalid["priority"]=99;rows.append(invalid);imported["tasks"]=rows;
        QVERIFY(!f.service.importPlanner(QString::fromUtf8(QJsonDocument(imported).toJson())));QCOMPARE(read(f.path),before);QCOMPARE(items(f.service,"planner").size(),1);
        QVERIFY(f.service.removeTask(id));QCOMPARE(items(f.service,"planner").size(),0);QVERIFY(f.service.importPlanner(exported));QCOMPARE(items(f.service,"planner").size(),1);
        QVERIFY(!f.service.importPlanner("{bad"));QVERIFY(!f.service.updateTask(id,{{"unknown","rejected"}}));
        QVERIFY(f.service.updateTask(id,{{"recurrence","none"}}));QVERIFY(f.service.completeTask(id));QCOMPARE(items(f.service,"planner").size(),0);QCOMPARE(items(f.service,"planner",{{"showCompleted",true}}).size(),1);
    }
    void storeAndSnapshotKeepContentOutOfConfigurationMetadata(){
        Fixture f;f.service.configure({consumer("notes")});QVERIFY(!f.service.createNote("fixture private content").isEmpty());
        const auto snapshot=QJsonDocument::fromVariant(f.service.snapshot()).toJson();QVERIFY(!snapshot.contains("fixture private content"));
        QCOMPARE(QDir(f.directory.path()).entryList(QDir::Files|QDir::NoDotAndDotDot).size(),0);QVERIFY(QFile::exists(f.path));
    }
};
QTEST_GUILESS_MAIN(ProductivityTests)
#include "tst_productivity.moc"
