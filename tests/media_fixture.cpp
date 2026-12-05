// Isolated QA session. Never linked into FluxBar or installed with it.
#include <QCoreApplication>
#include <QTimer>
#include <QFile>
#include <windows.h>
#include <SystemMediaTransportControlsInterop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.Storage.Streams.h>
int main(int argc,char **argv) {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);
    int result=1;
    try {
        QCoreApplication app(argc,argv);
        if(argc!=3&&argc!=4) return 2;
        bool validLifetime=true;const int lifetime=argc==4?QString::fromLocal8Bit(argv[3]).toInt(&validLifetime):20000;
        if(!validLifetime||lifetime<1000||lifetime>120000)return 2;
        WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"FluxBarMediaFixture";cls.lpfnWndProc=DefWindowProcW;RegisterClassW(&cls);
        HWND window=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"FluxBar media QA fixture",WS_OVERLAPPEDWINDOW,0,0,100,100,nullptr,nullptr,cls.hInstance,nullptr);
        if(!window) return 3;
        using namespace winrt::Windows::Media;
        auto interop=winrt::get_activation_factory<SystemMediaTransportControls,ISystemMediaTransportControlsInterop>();
        SystemMediaTransportControls controls{nullptr};
        winrt::check_hresult(interop->GetForWindow(window,winrt::guid_of<SystemMediaTransportControls>(),winrt::put_abi(controls)));
        controls.IsEnabled(true);controls.IsPlayEnabled(true);controls.IsPauseEnabled(true);controls.IsNextEnabled(true);controls.IsPreviousEnabled(true);
        controls.PlaybackStatus(MediaPlaybackStatus::Playing);
        auto update=controls.DisplayUpdater();update.Type(MediaPlaybackType::Music);update.MusicProperties().Title(L"FluxBar QA track");update.MusicProperties().Artist(L"Isolated test fixture");
        auto file=winrt::Windows::Storage::StorageFile::GetFileFromPathAsync(winrt::hstring(QString::fromLocal8Bit(argv[2]).toStdWString())).get();
        update.Thumbnail(winrt::Windows::Storage::Streams::RandomAccessStreamReference::CreateFromFile(file));update.Update();
        auto token=controls.ButtonPressed([&](const auto &,const SystemMediaTransportControlsButtonPressedEventArgs &event){
            const auto button=event.Button();
            QMetaObject::invokeMethod(&app,[&,button]{
                if(button==SystemMediaTransportControlsButton::Pause) controls.PlaybackStatus(MediaPlaybackStatus::Paused);
                if(button==SystemMediaTransportControlsButton::Play) controls.PlaybackStatus(MediaPlaybackStatus::Playing);
                if(button==SystemMediaTransportControlsButton::Next || button==SystemMediaTransportControlsButton::Previous) {
                    update.MusicProperties().Title(button==SystemMediaTransportControlsButton::Next?L"FluxBar QA next":L"FluxBar QA previous");update.Update();
                }
            },Qt::QueuedConnection);
        });
        QFile ready(QString::fromLocal8Bit(argv[1]));if(ready.open(QIODevice::WriteOnly)) ready.write("ready");
        QTimer::singleShot(lifetime,&app,&QCoreApplication::quit);result=app.exec();
        controls.ButtonPressed(token);controls.IsEnabled(false);DestroyWindow(window);
    } catch(const winrt::hresult_error &) {result=4;}
    winrt::uninit_apartment();return result;
}
