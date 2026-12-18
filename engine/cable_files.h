// HanamiVoice - VB-CABLE's driver pack as VB-Audio ships it (VBCABLE_Driver_Pack46.zip, www.vb-cable.com):
// every file's SHA-256. --install-cable and --remove-cable run its setup only once every one matches.
// build\build_app.ps1 checks the pack it carries against these (--verify-cable) and the zip against its own pin.
#pragma once

namespace hv {

struct PinnedFile {
    const wchar_t *name;
    const char *sha256;
};

constexpr PinnedFile kCableFiles[] = {
    {L"pin_in.ico", "934865449455103c1c5997d8220acd160c3891f8a870f8e745b743d12681ac42"},
    {L"pin_out.ico", "e8728a811e1f1af7d2ba31f77e47d449d5bba091e3e89a0df325ac7a3e67652c"},
    {L"readme.txt", "f865f3e78e37006d48e56c93f51eff4ca79acda9969854400d79bfa3db38a8d5"},
    {L"vbaudio_cable64_2003.cat", "70f88e34c857c999367eb5b0303e23f5676b15a79ed4054f374749232baa0e3a"},
    {L"vbaudio_cable64_2003.sys", "5a726f3f1616f587c9f118bf337fd359df3f7cb9fc967a14229d59a31f2a9720"},
    {L"vbaudio_cable64_vista.cat", "cc17731e91f2f071e4a108bba34a2b8dcb69ea5975f4b9c39fcbc670e5cf15fb"},
    {L"vbaudio_cable64_vista.sys", "703572fa9e8aa1616e6b2abd36b91a4718de77eadc02ae05ed2c8f304d058afc"},
    {L"vbaudio_cable64_win10.cat", "5d24c17858b49ad83bb856c66c24c5c2aecdb89cbaae2f8179c15d351124fa9f"},
    {L"vbaudio_cable64_win10.sys", "7ebcbbe7004d185f7b29613cd27fdc2dd71c1712224b767a74d2f66bdc33a7ef"},
    {L"vbaudio_cable64_win7.cat", "800b541f06bba3925ba058e7cc7ca837cfd4d845e073309eb2a9d36a2626403a"},
    {L"vbaudio_cable64_win7.sys", "c7f3be383c81ab9aa642479f95872e40e19a4cfd72d4c8d7de80abc11b713e21"},
    {L"vbaudio_cable64arm_win10.sys", "85c217af826c2e1d478b52afc7c2248889c8478030d44e8134bd4c23b8915216"},
    {L"vbaudio_cable_2003.cat", "23a10e3bcd6ffe0de6d3d67830be4c447724b3299e13e954dd6bd2257cf55da1"},
    {L"vbaudio_cable_2003.sys", "9650e20c38429d4680a7e603ecbe6601914ec4c94f8473112f21515bf53b84cf"},
    {L"vbaudio_cable_vista.cat", "810b30193a400b1559302c23f81ef8aaadf038b3caf3aff9bf200b59688a2def"},
    {L"vbaudio_cable_vista.sys", "8b02c26313b75ceb8fb9bd16b6b167cf70d7f3bc977dfc1986c0859f8c72b49f"},
    {L"vbaudio_cable_win7.cat", "1c38afacf115818c925bc26faf216e3563e85bbc4d6d793e5f76f2aa670d08e7"},
    {L"vbaudio_cable_win7.sys", "d047e3ee66e3ee023e598232ea22aa28dbb39adeabe818adfb2a72ab738df0b9"},
    {L"vbaudio_cable_xp.cat", "51434ebbda13caf3c7617ef3035126baacca3e523feaf6828b398d52503d70d2"},
    {L"vbaudio_cable_xp.sys", "9f9bc80a96cc94c761887749e51d9b4fb7ee6741ce624b8b2f9f85cd2e3fb02e"},
    {L"VBCABLE_ControlPanel.exe", "057d0965a633924acbb6bf6f74f3920e7abc65920f56976bb1d8d1e9fb8c43a1"},
    {L"VBCABLE_Setup.exe", "01ffc86b623ff3c75a883aa900c0215a89482988e1c8e55988fc0a9fb513dbed"},
    {L"VBCABLE_Setup_x64.exe", "734c35dfa6d98f48782a451633ceb471166ec70d60482fd89a1123d0ee3c4f41"},
    {L"vbMmeCable64_2003.inf", "73aa40eef245da221c6fc6ea3299983421c9a9051df8da7414652304f01bb835"},
    {L"vbMmeCable64_vista.inf", "340feb0ce66ffb7922595a763bf23d2fec07bed9e50b6cb6327e559174c515d4"},
    {L"vbMmeCable64_win10.inf", "cecf9181b6c85842d707330efc594824a749a1d9e01db46eba0e60e72f0a66ee"},
    {L"vbMmeCable64_win7.inf", "da35387ccfe813f5c553bb7e0caf4e67adbb4429e742c2bd3c2014f80e6ec516"},
    {L"vbMmeCable_2003.inf", "64b67f80535d92a1a8625b4c9b9f7302ed959cb375947ca993b8cbaf205d3569"},
    {L"vbMmeCable_vista.inf", "50761a7e817b3a5e96a4eb8e3d31fbc249b0601343dcb732dd3cbe0b0a70f232"},
    {L"vbMmeCable_win7.inf", "5664f33116c1021f4280cfde1c571554fbb70b5480bd58a4fd53b281cd4f515c"},
    {L"vbMmeCable_xp.inf", "58d9737fa732c11c8cc52839a3f61ecf2cb2a98a7dfffe423e3e591de7f56d46"},
};

constexpr const wchar_t *kCableSetup = L"VBCABLE_Setup_x64.exe";

}  // namespace hv
