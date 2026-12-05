#include "MediaSystem.h"
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <chrono>
#include <QImage>
#include <QColor>
#include <QMimeDatabase>
namespace {
template<class Operation> auto wait(Operation op) {
    if(op.wait_for(std::chrono::seconds(4))!=winrt::Windows::Foundation::AsyncStatus::Completed) {op.Cancel(); throw winrt::hresult_error(HRESULT_FROM_WIN32(ERROR_TIMEOUT));}
    return op.GetResults();
}
QString text(const winrt::hstring &s) {return QString::fromWCharArray(s.c_str(),int(s.size()));}
}
QVariantMap MediaSystem::read(const QString &selected,const QString &previousTrack,const QString &command) {
    try {
        struct Apartment {Apartment(){winrt::init_apartment(winrt::apartment_type::multi_threaded);} ~Apartment(){winrt::uninit_apartment();}} apartment;
        using namespace winrt::Windows::Media::Control;
        auto manager=wait(GlobalSystemMediaTransportControlsSessionManager::RequestAsync());
        auto sessions=manager.GetSessions(); auto session=manager.GetCurrentSession(); QVariantList entries;
        bool matched=false;
        for(const auto &item:sessions) {
            const auto id=text(item.SourceAppUserModelId()); entries.append(QVariantMap{{"id",id},{"name",id}});
            if(id==selected) { session=item; matched=true; }
        }
        // Both views and queued commands stay bound to the explicitly selected player.
        if(!selected.isEmpty()&&!matched)
            return {{"state","idle"},{"sessions",entries},{"artwork",""},{"commandAccepted",false}};
        if(!session && sessions.Size()) session=sessions.GetAt(0);
        if(!session) return {{"state","idle"},{"sessions",entries},{"artwork",""}};
        bool accepted=true;
        if(command=="toggle") accepted=wait(session.TryTogglePlayPauseAsync());
        else if(command=="next") accepted=wait(session.TrySkipNextAsync());
        else if(command=="previous") accepted=wait(session.TrySkipPreviousAsync());
        auto properties=wait(session.TryGetMediaPropertiesAsync()); auto playback=session.GetPlaybackInfo(); auto controls=playback.Controls(); auto timeline=session.GetTimelineProperties();
        const auto id=text(session.SourceAppUserModelId()), title=text(properties.Title()),artist=text(properties.Artist());
        const auto key=id+"\n"+title+"\n"+artist;
        const double duration=double((timeline.EndTime()-timeline.StartTime()).count())/10000000.0;
        const double position=qMax(0.0,double((timeline.Position()-timeline.StartTime()).count())/10000000.0);
        QVariantMap result{{"state","ready"},{"title",title},{"artist",artist},{"sessionId",id},{"sessions",entries},{"trackKey",key},
            {"playing",playback.PlaybackStatus()==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing},
            {"position",position},{"duration",qMax(0.0,duration)},{"canToggle",controls.IsPlayPauseToggleEnabled()},
            {"canNext",controls.IsNextEnabled()},{"canPrevious",controls.IsPreviousEnabled()},{"commandAccepted",accepted}};
        if(key!=previousTrack) {
            QString artwork;
            try { if(auto reference=properties.Thumbnail()) {
                auto stream=wait(reference.OpenReadAsync());
                if(stream.Size()>0 && stream.Size()<=2*1024*1024) {
                    using namespace winrt::Windows::Storage::Streams;
                    auto buffer=wait(stream.ReadAsync(Buffer(uint32_t(stream.Size())),uint32_t(stream.Size()),InputStreamOptions::None));
                    auto reader=DataReader::FromBuffer(buffer); QByteArray bytes(int(buffer.Length()),Qt::Uninitialized);
                    reader.ReadBytes(winrt::array_view<uint8_t>(reinterpret_cast<uint8_t *>(bytes.data()),reinterpret_cast<uint8_t *>(bytes.data()+bytes.size())));
                    // Some players report a comma-separated MIME alias list.
                    // A data URL accepts exactly one MIME type.
                    auto mime=QMimeDatabase().mimeTypeForData(bytes).name();
                    if(!mime.startsWith("image/"))mime=text(stream.ContentType()).section(',',0,0).trimmed().toLower();
                    if(mime.startsWith("image/")) artwork="data:"+mime+";base64,"+QString::fromLatin1(bytes.toBase64());
                    auto picture=QImage::fromData(bytes);if(!picture.isNull()) {
                        picture=picture.scaled(12,12,Qt::IgnoreAspectRatio,Qt::FastTransformation);int r=0,g=0,b=0;
                        for(int y=0;y<picture.height();++y)for(int x=0;x<picture.width();++x){auto c=picture.pixelColor(x,y);r+=c.red();g+=c.green();b+=c.blue();}
                        const int n=picture.width()*picture.height();QColor c(r/n,g/n,b/n);c.setHslF(c.hslHueF()<0?0:c.hslHueF(),qMin(0.5,c.hslSaturationF()),0.65);result["artworkAccent"]=c.name();
                    }
                }
            }} catch(const winrt::hresult_error &) { /* Optional artwork must not discard valid media metadata. */ }
            result["artwork"]=artwork;
        }
        return result;
    } catch(const winrt::hresult_error &error) {return {{"state","unavailable"},{"errorCode",QString::number(quint32(error.code().value),16)},{"artwork",""}};}
}
