// HanamiVoice - VB-CABLE: finding its endpoints, installing and removing it, and naming its endpoints.
#pragma once
#include <windows.h>
#include <mmdeviceapi.h>

#include <string>
#include <vector>

namespace hv {

// Exit codes of --install-cable, --remove-cable, --rename-cable and --verify-cable (Hanami's voice.py
// maps them to messages). Clear of 0-5, which the other modes use.
enum CableExit : int {
    kCableDone = 0,             // done (installed and named, removed, named, verified)
    kNotAdministrator = 21,     // the setup needs administrator permission
    kFilesChanged = 22,         // a file of the pack is missing or not as VB-Audio ships it
    kSetupNotStarted = 23,
    kSetupFailed = 24,          // the setup ran and reported a failure
    kNotNamed = 25,             // installed, but its endpoints are not there yet to be named
    kAccessDenied = 26,         // naming needs administrator permission
    kNameFailed = 27,
    kSetupBlocked = 28,         // HANAMI_VOICE_NO_SETUP is set (tests): the setup is never run
};

constexpr const wchar_t *kCableInterface = L"VB-Audio Virtual Cable";   // the adapter, as its INF names it
constexpr const wchar_t *kMicName = L"Hanami Microphone";               // "CABLE Output", renamed
constexpr const wchar_t *kFeedName = L"Hanami Microphone Feed";         // "CABLE Input", renamed

// The pins' names, as the driver gives them (its MediaCategories names): a rename of an endpoint
// changes its description, never these.
constexpr const wchar_t *kMicPin = L"CABLE Output";
constexpr const wchar_t *kFeedPin = L"CABLE Input";

struct EndpointInfo {
    bool capture = false;
    DWORD state = 0;
    std::wstring id;
    std::wstring name;            // PKEY_Device_FriendlyName: "<desc> (<interface>)"
    std::wstring desc;            // PKEY_Device_DeviceDesc: what a rename changes
    std::wstring interface_name;  // PKEY_DeviceInterface_FriendlyName: the adapter's name
    std::wstring pin;             // the name of the driver's pin it is connected to ('' if unknown)
};

// What an endpoint is to Hanami, told by its adapter and the driver's pin, never by its own name.
// Only if the pin's name cannot be read is its description looked at, as VB-CABLE names it or
// Hanami renames it.
enum class CableRole { None, Microphone, Feed, Other };
CableRole cable_role(const EndpointInfo &e);
const wchar_t *role_name(CableRole r);

// pins: the driver's pin is asked for every active endpoint, not only VB-CABLE's (--list).
std::vector<EndpointInfo> audio_endpoints(IMMDeviceEnumerator *e, EDataFlow flow, DWORD states, bool pins = false);

// The renaming, apart from Windows: what each endpoint should be called, and how it is written.
struct NameWriter {
    virtual ~NameWriter() = default;
    virtual HRESULT write(const EndpointInfo &e, const std::wstring &name) = 0;
};
// Names the microphone and the feed (kMicName, kFeedName), skipping one already named so. CableExit:
// kCableDone, kNotNamed (not both there), kAccessDenied or kNameFailed.
int name_endpoints(std::vector<EndpointInfo> &found, NameWriter &writer, std::string &report);

int run_install_cable(const std::wstring &folder);
int run_remove_cable(const std::wstring &folder);
int run_verify_cable(const std::wstring &folder);
// Naming without administrator permission first (IPolicyConfig), then with it. fake: a file standing in
// for the endpoints (tests); deny: its writes are refused as without permission.
int run_rename_cable(const std::wstring &fake, bool deny);

std::wstring cable_folder();      // vbcable\ beside HanamiVoice.exe

}  // namespace hv
