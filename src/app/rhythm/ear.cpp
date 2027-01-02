#include "app/rhythm/ear.h"
#include <windows.h>
#include <audioclient.h>
#include <audioclientactivationparams.h>
#include <mmdeviceapi.h>
#include <tlhelp32.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>

#pragma comment(lib, "mmdevapi.lib")
#pragma comment(lib, "windowsapp.lib")

using Microsoft::WRL::ComPtr;

namespace {
    constexpr int kRate = 48000;

    // The first of the processes with this name, the one that started the others. 0: it is not open.
    DWORD processNamed(const wchar_t* name) {
        const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (all == INVALID_HANDLE_VALUE) return 0;
        std::vector<std::pair<DWORD, DWORD>> found;  // and who started it
        PROCESSENTRY32W e{};
        e.dwSize = sizeof e;
        for (BOOL more = Process32FirstW(all, &e); more; more = Process32NextW(all, &e))
            if (_wcsicmp(e.szExeFile, name) == 0) found.push_back({e.th32ProcessID, e.th32ParentProcessID});
        CloseHandle(all);
        for (const auto& [id, parent] : found)
            if (std::none_of(found.begin(), found.end(), [&, by = parent](const auto& f) { return f.first == by; })) return id;
        return found.empty() ? 0 : found.front().first;
    }

    // Windows answers in another thread.
    class Answer : public Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, Microsoft::WRL::FtmBase, IActivateAudioInterfaceCompletionHandler> {
    public:
        Answer() : done(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {}
        ~Answer() { CloseHandle(done); }
        STDMETHOD(ActivateCompleted)(IActivateAudioInterfaceAsyncOperation*) override {
            SetEvent(done);
            return S_OK;
        }
        HANDLE done;
    };

    ComPtr<IAudioClient> onlyOf(DWORD process) {
        AUDIOCLIENT_ACTIVATION_PARAMS p{};
        p.ActivationType = AUDIOCLIENT_ACTIVATION_TYPE_PROCESS_LOOPBACK;
        p.ProcessLoopbackParams.ProcessLoopbackMode = PROCESS_LOOPBACK_MODE_INCLUDE_TARGET_PROCESS_TREE;
        p.ProcessLoopbackParams.TargetProcessId = process;
        PROPVARIANT v{};
        v.vt = VT_BLOB;
        v.blob.cbSize = sizeof p;
        v.blob.pBlobData = reinterpret_cast<BYTE*>(&p);
        const auto answer = Microsoft::WRL::Make<Answer>();
        ComPtr<IActivateAudioInterfaceAsyncOperation> work;
        if (!answer || FAILED(ActivateAudioInterfaceAsync(VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK, __uuidof(IAudioClient), &v, answer.Get(), &work))) return nullptr;
        if (WaitForSingleObject(answer->done, 4000) != WAIT_OBJECT_0) return nullptr;
        HRESULT how = E_FAIL;
        ComPtr<IUnknown> made;
        ComPtr<IAudioClient> client;
        if (FAILED(work->GetActivateResult(&how, &made)) || FAILED(how) || !made || FAILED(made.As(&client))) return nullptr;
        return client;
    }

    ComPtr<IAudioClient> allOfIt() {
        ComPtr<IMMDeviceEnumerator> devices;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices))) || FAILED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &device))
            || FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(client.GetAddressOf())))) return nullptr;
        return client;
    }

    bool begin(IAudioClient* c, ComPtr<IAudioCaptureClient>& from) {
        WAVEFORMATEX f{};
        f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
        f.nChannels = 2;
        f.nSamplesPerSec = kRate;
        f.wBitsPerSample = 32;
        f.nBlockAlign = 8;
        f.nAvgBytesPerSec = kRate * 8;
        constexpr DWORD kHow = AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        return SUCCEEDED(c->Initialize(AUDCLNT_SHAREMODE_SHARED, kHow, 2000000, 0, &f, nullptr)) && SUCCEEDED(c->GetService(IID_PPV_ARGS(&from))) && SUCCEEDED(c->Start());
    }
}

struct Ear::Data {
    mutable std::mutex lock;
    std::vector<Heard> heard;
    Song song;
    std::string error;
    std::atomic<bool> goes{false}, all{false};
    std::thread hearing, asking;

    void hear();
    void ask();
};

double Ear::clock() {
    static const double each = [] {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        return 1. / double(f.QuadPart);
    }();
    LARGE_INTEGER n;
    QueryPerformanceCounter(&n);
    return double(n.QuadPart) * each;
}

void Ear::Data::hear() {
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return;
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    while (goes) {
        bool spotify = false;
        {
            const std::lock_guard g(lock);
            spotify = !song.known || song.isSpotify;
        }
        const DWORD process = spotify ? processNamed(L"Spotify.exe") : 0;
        ComPtr<IAudioClient> client = process ? onlyOf(process) : nullptr;
        ComPtr<IAudioCaptureClient> from;
        bool alone = client && begin(client.Get(), from);
        if (!alone) {
            from.Reset();
            client = allOfIt();
            if (!client || !begin(client.Get(), from)) {
                const std::lock_guard g(lock);
                error = "Windows does not let this program hear what the PC plays.";
                client.Reset();
            }
        }
        if (!client) {
            for (int k = 0; k < 20 && goes; k++) Sleep(100);
            continue;
        }
        all = !alone;
        {
            const std::lock_guard g(lock);
            error.clear();
        }
        float heldMiddle = 0, heldSide = 0;
        bool half = false;
        double checked = Ear::clock();
        while (goes) {
            UINT32 waits = 0;
            if (FAILED(from->GetNextPacketSize(&waits))) break;  // the speakers changed
            if (!waits) {
                Sleep(4);
                // Spotify opened or closed
                if (const double now = Ear::clock(); now - checked > 3) {
                    checked = now;
                    if ((spotify ? processNamed(L"Spotify.exe") : 0) != process) break;
                }
                continue;
            }
            BYTE* data = nullptr;
            UINT32 count = 0;
            DWORD flags = 0;
            UINT64 place = 0, when = 0;
            if (FAILED(from->GetBuffer(&data, &count, &flags, &place, &when))) break;
            Heard h;
            const auto* s = reinterpret_cast<const float*>(data);
            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
            for (UINT32 i = 0; i < count; i++) {
                const float a = silent ? 0 : s[2 * i], b = silent ? 0 : s[2 * i + 1], m = (a + b) * .5f, d = (a - b) * .5f;
                // half as many: two of them are one
                if (half) h.middle.push_back((heldMiddle + m) * .5f), h.side.push_back((heldSide + d) * .5f);
                heldMiddle = m, heldSide = d;
                half = !half;
            }
            h.until = (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) || !when ? Ear::clock() : double(when) * 1e-7 + double(count) / kRate;
            from->ReleaseBuffer(count);
            const std::lock_guard g(lock);
            heard.push_back(std::move(h));
            if (heard.size() > 3000) heard.erase(heard.begin(), heard.begin() + 1500);  // nobody takes them
        }
        client->Stop();
    }
    CoUninitialize();
}

void Ear::Data::ask() {
    using namespace winrt::Windows::Media::Control;
    winrt::init_apartment();
    try {
        const auto manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        while (goes) {
            Song s;
            try {
                // Spotify first, whatever else is open
                GlobalSystemMediaTransportControlsSession chosen = manager.GetCurrentSession();
                for (const auto& one : manager.GetSessions())
                    if (std::wstring_view(one.SourceAppUserModelId()).find(L"potify") != std::wstring_view::npos) chosen = one, s.isSpotify = true;
                if (chosen) {
                    const auto about = chosen.TryGetMediaPropertiesAsync().get();
                    s.title = winrt::to_string(about.Title());
                    s.artist = winrt::to_string(about.Artist());
                    s.playing = chosen.GetPlaybackInfo().PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                    const auto line = chosen.GetTimelineProperties();
                    const auto seconds = [](const winrt::Windows::Foundation::TimeSpan& t) { return std::chrono::duration<double>(t).count(); };
                    s.at = Ear::clock();
                    s.position = seconds(line.Position());
                    if (s.playing) s.position += std::clamp(seconds(winrt::clock::now() - line.LastUpdatedTime()), 0., 36000.);
                    s.lasts = seconds(line.EndTime() - line.StartTime());
                    s.known = !s.title.empty();
                }
            } catch (const winrt::hresult_error&) {
                s = {};
            }
            {
                const std::lock_guard g(lock);
                song = s;
            }
            for (int k = 0; k < 5 && goes; k++) Sleep(100);
        }
    } catch (const winrt::hresult_error&) {
        // an old Windows: the song has no name, and everything else goes on
    }
    winrt::uninit_apartment();
}

Ear::Ear() : d_(std::make_unique<Data>()) {}
Ear::~Ear() { close(); }

void Ear::open() {
    if (d_->goes.exchange(true)) return;
    d_->hearing = std::thread([this] { d_->hear(); });
    d_->asking = std::thread([this] { d_->ask(); });
}

void Ear::close() {
    d_->goes = false;
    if (d_->hearing.joinable()) d_->hearing.join();
    if (d_->asking.joinable()) d_->asking.join();
    d_->heard.clear();
}

std::vector<Ear::Heard> Ear::take() {
    const std::lock_guard g(d_->lock);
    return std::exchange(d_->heard, {});
}

Ear::Song Ear::song() const {
    const std::lock_guard g(d_->lock);
    return d_->song;
}

bool Ear::hearsAll() const { return d_->all; }

std::string Ear::error() const {
    const std::lock_guard g(d_->lock);
    return d_->error;
}
