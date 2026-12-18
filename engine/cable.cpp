// HanamiVoice - VB-CABLE.
//
//   --install-cable [--cable-folder <dir>]   run as administrator: verify the pack, run its setup, name
//                                            its endpoints Hanami Microphone and Hanami Microphone Feed
//   --remove-cable [--cable-folder <dir>]    run as administrator: verify the pack, run its uninstall
//   --verify-cable [--cable-folder <dir>]    only verify the pack (the build, tests)
//   --rename-cable [--fake <file> [--deny]]  name the endpoints; --fake: a file stands in for them (tests)
//
// The pack is VB-Audio's, carried in vbcable\ beside this exe as VB-Audio ships it. Its setup is run
// only from a copy of the bytes that were checked (cable_files.h), written into a folder of
// %SystemRoot%\Temp that only SYSTEM and administrators can write to: the vbcable\ folder is the
// user's to write, and a file changed between the check and the run would otherwise run as
// administrator.
//
// Endpoints are found by their adapter (PKEY_DeviceInterface_FriendlyName, "VB-Audio Virtual Cable")
// and the driver's pin they connect to (IDeviceTopology), so renamed ones are still found.
//
// Naming writes PKEY_Device_DeviceDesc. Two routes, tried in turn:
//   - IPolicyConfig::SetPropertyValue, as Windows' Sound control panel (mmsys.cpl) does it: the
//     AudioEndpointBuilder service writes the property. It asks for no administrator permission.
//   - IMMDevice::OpenPropertyStore(STGM_READWRITE): administrators only.
#include <initguid.h>
#include <windows.h>
#include <bcrypt.h>
#include <devicetopology.h>
#include <functiondiscoverykeys_devpkey.h>
#include <mmdeviceapi.h>
#include <sddl.h>

#include <cstdio>
#include <cwctype>
#include <map>
#include <string>
#include <vector>

#include "cable.h"
#include "cable_files.h"
#include "util.h"

namespace hv {

namespace {

// IPolicyConfig (Windows 7 and later; undocumented, unchanged since): Hanami's audio.py uses its
// SetDefaultEndpoint, the method after SetPropertyValue.
const CLSID kPolicyConfigClient = {0x870af99c, 0x171d, 0x4f9e, {0xaf, 0x0d, 0xe6, 0x3d, 0xf4, 0x0c, 0x2b, 0xc9}};
const IID kIPolicyConfig = {0xf8679f50, 0x850a, 0x41cf, {0x9c, 0x72, 0x43, 0x0f, 0x29, 0x02, 0x90, 0xc8}};

struct IPolicyConfig : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMixFormat(PCWSTR, WAVEFORMATEX **) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetDeviceFormat(PCWSTR, INT, WAVEFORMATEX **) = 0;
    virtual HRESULT STDMETHODCALLTYPE ResetDeviceFormat(PCWSTR) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDeviceFormat(PCWSTR, WAVEFORMATEX *, WAVEFORMATEX *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProcessingPeriod(PCWSTR, INT, PINT64, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetProcessingPeriod(PCWSTR, PINT64) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetShareMode(PCWSTR, void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetShareMode(PCWSTR, void *) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyValue(PCWSTR, BOOL, const PROPERTYKEY &, PROPVARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetPropertyValue(PCWSTR, BOOL, const PROPERTYKEY &, PROPVARIANT *) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR, ERole) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetEndpointVisibility(PCWSTR, INT) = 0;
};

template <class T> void release(T *&p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

std::wstring lower(std::wstring s) {
    for (auto &c : s) c = (wchar_t)towlower(c);
    return s;
}

bool same_ci(const std::wstring &a, const wchar_t *b) { return lower(a) == lower(b); }
bool contains_ci(const std::wstring &hay, const wchar_t *needle) { return lower(hay).find(lower(needle)) != std::wstring::npos; }

std::wstring prop_string(IPropertyStore *ps, const PROPERTYKEY &key) {
    std::wstring s;
    PROPVARIANT v;
    PropVariantInit(&v);
    if (SUCCEEDED(ps->GetValue(key, &v)) && v.vt == VT_LPWSTR && v.pwszVal) s = v.pwszVal;
    PropVariantClear(&v);
    return s;
}

// The name of the driver's pin the endpoint is connected to: a KS pin's name (KSPROPERTY_PIN_NAME,
// from the driver's MediaCategories), which a rename of the endpoint leaves as it is.
std::wstring pin_name(IMMDevice *d) {
    std::wstring name;
    IDeviceTopology *topology = nullptr;
    IConnector *connector = nullptr, *other = nullptr;
    IPart *part = nullptr;
    if (SUCCEEDED(d->Activate(__uuidof(IDeviceTopology), CLSCTX_ALL, nullptr, (void **)&topology)) && topology &&
        SUCCEEDED(topology->GetConnector(0, &connector)) && connector &&
        SUCCEEDED(connector->GetConnectedTo(&other)) && other &&
        SUCCEEDED(other->QueryInterface(__uuidof(IPart), (void **)&part)) && part) {
        LPWSTR n = nullptr;
        if (SUCCEEDED(part->GetName(&n)) && n) {
            name = n;
            CoTaskMemFree(n);
        }
    }
    release(part);
    release(other);
    release(connector);
    release(topology);
    return name;
}

IMMDeviceEnumerator *enumerator() {
    IMMDeviceEnumerator *e = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void **)&e);
    return e;
}

constexpr DWORD kPresent = DEVICE_STATE_ACTIVE | DEVICE_STATE_DISABLED | DEVICE_STATE_UNPLUGGED;

std::vector<EndpointInfo> all_endpoints(IMMDeviceEnumerator *e, DWORD states) {
    std::vector<EndpointInfo> found = audio_endpoints(e, eCapture, states);
    for (auto &r : audio_endpoints(e, eRender, states)) found.push_back(r);
    return found;
}

// ------------------------------------------------------------------ writing a name

PROPVARIANT text_value(const std::wstring &text) {
    PROPVARIANT v;
    PropVariantInit(&v);
    v.vt = VT_LPWSTR;
    v.pwszVal = const_cast<LPWSTR>(text.c_str());   // not freed: it is the string's
    return v;
}

struct PolicyWriter : NameWriter {
    HRESULT write(const EndpointInfo &e, const std::wstring &name) override {
        IPolicyConfig *policy = nullptr;
        HRESULT hr = CoCreateInstance(kPolicyConfigClient, nullptr, CLSCTX_ALL, kIPolicyConfig, (void **)&policy);
        if (FAILED(hr) || !policy) return FAILED(hr) ? hr : E_NOINTERFACE;
        PROPVARIANT v = text_value(name);
        hr = policy->SetPropertyValue(e.id.c_str(), FALSE, PKEY_Device_DeviceDesc, &v);
        policy->Release();
        return hr;
    }
};

struct StoreWriter : NameWriter {
    HRESULT write(const EndpointInfo &e, const std::wstring &name) override {
        IMMDeviceEnumerator *en = enumerator();
        if (!en) return E_FAIL;
        IMMDevice *d = nullptr;
        IPropertyStore *ps = nullptr;
        HRESULT hr = en->GetDevice(e.id.c_str(), &d);
        if (SUCCEEDED(hr)) hr = d->OpenPropertyStore(STGM_READWRITE, &ps);
        if (SUCCEEDED(hr)) {
            PROPVARIANT v = text_value(name);
            hr = ps->SetValue(PKEY_Device_DeviceDesc, v);
            if (SUCCEEDED(hr)) hr = ps->Commit();
        }
        release(ps);
        release(d);
        en->Release();
        return hr;
    }
};

// One route, then the other if it failed.
struct EitherWriter : NameWriter {
    NameWriter &first, &second;
    EitherWriter(NameWriter &a, NameWriter &b) : first(a), second(b) {}
    HRESULT write(const EndpointInfo &e, const std::wstring &name) override {
        HRESULT a = first.write(e, name);
        if (SUCCEEDED(a)) return a;
        HRESULT b = second.write(e, name);
        if (SUCCEEDED(b)) return b;
        logf("naming failed: 0x%08lx, then 0x%08lx", (unsigned long)a, (unsigned long)b);
        return (a == E_ACCESSDENIED || b == E_ACCESSDENIED) ? E_ACCESSDENIED : b;
    }
};

// ------------------------------------------------------------------ tests' stand-in

// One endpoint a line, tab-separated: capture|render, state, id, interface, pin, desc.
bool load_fake(const std::wstring &path, std::vector<EndpointInfo> &out) {
    std::vector<uint8_t> raw;
    if (!read_file(path, raw)) return false;
    std::wstring text = wide(std::string(raw.begin(), raw.end()));
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.empty()) continue;
        std::vector<std::wstring> f;
        size_t s = 0;
        for (;;) {
            size_t t = line.find(L'\t', s);
            f.push_back(line.substr(s, t == std::wstring::npos ? std::wstring::npos : t - s));
            if (t == std::wstring::npos) break;
            s = t + 1;
        }
        if (f.size() != 6) return false;
        EndpointInfo e;
        e.capture = f[0] == L"capture";
        e.state = (DWORD)wcstoul(f[1].c_str(), nullptr, 10);
        e.id = f[2];
        e.interface_name = f[3];
        e.pin = f[4];
        e.desc = f[5];
        e.name = e.desc + L" (" + e.interface_name + L")";
        out.push_back(e);
    }
    return true;
}

bool save_fake(const std::wstring &path, const std::vector<EndpointInfo> &eps) {
    std::wstring text;
    for (const auto &e : eps)
        text += std::wstring(e.capture ? L"capture" : L"render") + L"\t" + std::to_wstring(e.state) + L"\t" + e.id +
                L"\t" + e.interface_name + L"\t" + e.pin + L"\t" + e.desc + L"\n";
    std::string bytes = utf8(text);
    return write_file(path, bytes.data(), bytes.size());
}

struct FakeWriter : NameWriter {
    std::vector<EndpointInfo> &eps;
    bool deny;
    FakeWriter(std::vector<EndpointInfo> &e, bool d) : eps(e), deny(d) {}
    HRESULT write(const EndpointInfo &e, const std::wstring &name) override {
        if (deny) return E_ACCESSDENIED;
        for (auto &x : eps)
            if (x.id == e.id) {
                x.desc = name;
                x.name = name + L" (" + x.interface_name + L")";
                return S_OK;
            }
        return E_INVALIDARG;
    }
};

// ------------------------------------------------------------------ the pack

std::string hex(const uint8_t *p, size_t n) {
    static const char *d = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; i++) {
        s += d[p[i] >> 4];
        s += d[p[i] & 15];
    }
    return s;
}

bool sha256(const std::vector<uint8_t> &data, std::string &out) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
    uint8_t digest[32];
    bool ok = BCryptHash(alg, nullptr, 0, (PUCHAR)data.data(), (ULONG)data.size(), digest, sizeof digest) == 0;
    BCryptCloseAlgorithmProvider(alg, 0);
    if (ok) out = hex(digest, sizeof digest);
    return ok;
}

// Every pinned file, read once and checked: the bytes that were checked are the ones used.
bool read_pack(const std::wstring &folder, std::map<std::wstring, std::vector<uint8_t>> &files) {
    for (const PinnedFile &f : kCableFiles) {
        std::vector<uint8_t> data;
        std::string digest;
        if (!read_file(folder + L"\\" + f.name, data) || !sha256(data, digest) || digest != f.sha256) {
            logf("VB-CABLE file changed or missing: %s", utf8(f.name).c_str());
            return false;
        }
        files[f.name] = std::move(data);
    }
    return true;
}

bool elevated() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    TOKEN_ELEVATION e = {};
    DWORD size = 0;
    bool yes = GetTokenInformation(token, TokenElevation, &e, sizeof e, &size) && e.TokenIsElevated;
    CloseHandle(token);
    return yes;
}

bool setup_blocked() {
    wchar_t v[8] = {};
    return GetEnvironmentVariableW(L"HANAMI_VOICE_NO_SETUP", v, 8) > 0 && v[0] == L'1';
}

// A folder only SYSTEM and administrators may write to, holding the checked bytes.
std::wstring protected_copy(const std::map<std::wstring, std::vector<uint8_t>> &files) {
    wchar_t windows[MAX_PATH] = {};
    if (!GetWindowsDirectoryW(windows, MAX_PATH)) return L"";
    std::wstring dir = std::wstring(windows) + L"\\Temp\\HanamiVoice-cable-" + std::to_wstring(GetCurrentProcessId()) +
                       L"-" + std::to_wstring(GetTickCount64());
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)", SDDL_REVISION_1,
                                                              &sd, nullptr))
        return L"";
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof sa;
    sa.lpSecurityDescriptor = sd;
    bool made = CreateDirectoryW(dir.c_str(), &sa) != 0;
    LocalFree(sd);
    if (!made) return L"";
    for (const auto &f : files)
        if (!write_file(dir + L"\\" + f.first, f.second.data(), f.second.size())) return L"";
    return dir;
}

void remove_copy(const std::wstring &dir, const std::map<std::wstring, std::vector<uint8_t>> &files) {
    if (dir.empty()) return;
    for (const auto &f : files) DeleteFileW((dir + L"\\" + f.first).c_str());
    RemoveDirectoryW(dir.c_str());
}

// VB-Audio's setup, from the protected copy: -i installs, -u removes, -h without its window.
int run_setup(const std::wstring &folder, const wchar_t *action) {
    std::map<std::wstring, std::vector<uint8_t>> files;
    if (!read_pack(folder, files)) return kFilesChanged;
    if (!elevated()) return kNotAdministrator;
    if (setup_blocked()) return kSetupBlocked;
    std::wstring dir = protected_copy(files);
    if (dir.empty()) {
        logf("the protected copy was not made: %lu", GetLastError());
        return kSetupNotStarted;
    }
    std::wstring exe = dir + L"\\" + kCableSetup;
    std::wstring cmd = L"\"" + exe + L"\" " + action + L" -h";
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    int result = kSetupNotStarted;
    if (CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir.c_str(), &si,
                       &pi)) {
        DWORD code = 1;
        if (WaitForSingleObject(pi.hProcess, 10 * 60 * 1000) == WAIT_OBJECT_0 && GetExitCodeProcess(pi.hProcess, &code))
            result = code == 0 ? kCableDone : kSetupFailed;
        else
            result = kSetupFailed;
        if (code != 0) logf("the VB-CABLE setup answered %lu", code);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    remove_copy(dir, files);
    return result;
}

// Name the endpoints with writer, then read them again to see the names took.
int name_real(NameWriter &writer, std::string &report) {
    IMMDeviceEnumerator *e = enumerator();
    if (!e) return kNameFailed;
    std::vector<EndpointInfo> found = all_endpoints(e, kPresent);
    int code = name_endpoints(found, writer, report);
    if (code == kCableDone) {
        for (const auto &ep : all_endpoints(e, kPresent)) {
            CableRole r = cable_role(ep);
            if ((r == CableRole::Microphone && ep.desc != kMicName) || (r == CableRole::Feed && ep.desc != kFeedName)) {
                report += "not named: " + utf8(ep.desc) + "\n";
                code = kNameFailed;
            }
        }
    }
    e->Release();
    return code;
}

bool both_there() {
    IMMDeviceEnumerator *e = enumerator();
    if (!e) return false;
    bool mic = false, feed = false;
    for (const auto &ep : all_endpoints(e, kPresent)) {
        mic = mic || cable_role(ep) == CableRole::Microphone;
        feed = feed || cable_role(ep) == CableRole::Feed;
    }
    e->Release();
    return mic && feed;
}

}  // namespace

// ------------------------------------------------------------------ finding endpoints

std::vector<EndpointInfo> audio_endpoints(IMMDeviceEnumerator *e, EDataFlow flow, DWORD states, bool pins) {
    std::vector<EndpointInfo> list;
    IMMDeviceCollection *col = nullptr;
    if (!e || FAILED(e->EnumAudioEndpoints(flow, states, &col))) return list;
    UINT n = 0;
    col->GetCount(&n);
    for (UINT i = 0; i < n; i++) {
        IMMDevice *d = nullptr;
        if (FAILED(col->Item(i, &d)) || !d) continue;
        EndpointInfo ep;
        ep.capture = flow == eCapture;
        d->GetState(&ep.state);
        LPWSTR id = nullptr;
        if (SUCCEEDED(d->GetId(&id)) && id) {
            ep.id = id;
            CoTaskMemFree(id);
        }
        IPropertyStore *ps = nullptr;
        if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &ps)) && ps) {
            ep.name = prop_string(ps, PKEY_Device_FriendlyName);
            ep.desc = prop_string(ps, PKEY_Device_DeviceDesc);
            ep.interface_name = prop_string(ps, PKEY_DeviceInterface_FriendlyName);
            ps->Release();
        }
        if ((pins || contains_ci(ep.interface_name, kCableInterface)) && ep.state == DEVICE_STATE_ACTIVE) ep.pin = pin_name(d);
        list.push_back(ep);
        d->Release();
    }
    col->Release();
    return list;
}

CableRole cable_role(const EndpointInfo &e) {
    if (!contains_ci(e.interface_name, kCableInterface)) return CableRole::None;
    if (!e.pin.empty()) {
        if (e.capture) return same_ci(e.pin, kMicPin) ? CableRole::Microphone : CableRole::Other;
        return same_ci(e.pin, kFeedPin) ? CableRole::Feed : CableRole::Other;   // not "CABLE In 16 Ch"
    }
    // The pin's name unknown (an endpoint not active has no topology to ask)
    if (e.capture) return CableRole::Microphone;                           // VB-CABLE has one capture endpoint
    if (same_ci(e.desc, kFeedPin) || same_ci(e.desc, kFeedName)) return CableRole::Feed;
    return CableRole::Other;
}

const wchar_t *role_name(CableRole r) {
    switch (r) {
        case CableRole::Microphone: return L"microphone";
        case CableRole::Feed: return L"feed";
        case CableRole::Other: return L"other";
        default: return L"";
    }
}

int name_endpoints(std::vector<EndpointInfo> &found, NameWriter &writer, std::string &report) {
    const EndpointInfo *mic = nullptr, *feed = nullptr;
    for (const auto &ep : found) {
        CableRole r = cable_role(ep);
        if (r == CableRole::Microphone && !mic) mic = &ep;
        if (r == CableRole::Feed && !feed) feed = &ep;
    }
    if (!mic || !feed) {
        report += "VB-CABLE's endpoints are not there\n";
        return kNotNamed;
    }
    bool denied = false, failed = false;
    const std::pair<const EndpointInfo *, const wchar_t *> wanted[] = {{mic, kMicName}, {feed, kFeedName}};
    for (const auto &[ep, name] : wanted) {
        if (ep->desc == name) {
            report += "already " + utf8(name) + "\n";
            continue;
        }
        EndpointInfo copy = *ep;
        HRESULT hr = writer.write(copy, name);
        char line[64];
        snprintf(line, sizeof line, " (0x%08lx)\n", (unsigned long)hr);
        report += utf8(copy.desc) + " -> " + utf8(name) + (SUCCEEDED(hr) ? std::string("\n") : std::string(line));
        if (hr == E_ACCESSDENIED) denied = true;
        else if (FAILED(hr)) failed = true;
    }
    if (denied) return kAccessDenied;
    return failed ? kNameFailed : kCableDone;
}

std::wstring cable_folder() { return exe_dir() + L"\\vbcable"; }

int run_verify_cable(const std::wstring &folder) {
    std::map<std::wstring, std::vector<uint8_t>> files;
    return read_pack(folder, files) ? kCableDone : kFilesChanged;
}

int run_install_cable(const std::wstring &folder) {
    int code = run_setup(folder, L"-i");
    if (code != kCableDone) return code;
    if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return kNotNamed;
    // The endpoints usually come within seconds; on some PCs only once Windows has restarted, and
    // Hanami names them then, without administrator permission (--rename-cable).
    for (int i = 0; i < 30 && !both_there(); i++) Sleep(500);
    StoreWriter store;
    PolicyWriter policy;
    EitherWriter writer(store, policy);
    std::string report;
    int named = name_real(writer, report);
    logf("%s", report.c_str());
    CoUninitialize();
    return named == kCableDone ? kCableDone : kNotNamed;
}

int run_remove_cable(const std::wstring &folder) { return run_setup(folder, L"-u"); }

int run_rename_cable(const std::wstring &fake, bool deny) {
    std::string report;
    int code;
    if (!fake.empty()) {
        std::vector<EndpointInfo> eps;
        if (!load_fake(fake, eps)) return kNameFailed;
        FakeWriter writer(eps, deny);
        code = name_endpoints(eps, writer, report);
        if (!save_fake(fake, eps)) return kNameFailed;
    } else {
        if (FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) return kNameFailed;
        PolicyWriter policy;
        StoreWriter store;
        EitherWriter writer(policy, store);
        code = name_real(writer, report);
        CoUninitialize();
    }
    out(report);
    return code;
}

}  // namespace hv
