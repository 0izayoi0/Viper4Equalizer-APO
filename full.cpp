#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include <cctype>
#include <stdexcept>
#include "json.hpp"
#include "plugin_abi.h"
#include "viper/ViPER.h"
#ifdef _WIN32
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <commdlg.h>
#include <cstdlib>
#endif
using P = viper::ViPERParams;
struct Ctl { int tab; std::string name; float lo, hi, def; bool toggle, whole; std::function<void(P&, float)> set; };
static const char *TABS[] = {"Output", "Tone", "Extra bass", "Spatial", "Reverb", "Dynamics", "Multiband", "Dynamic EQ"};
static float db(float d) { return d * 0.1151293f; }

using Band = viper::MultibandCompressorBandParams;
struct Mbx { const char *key, *suffix; float lo, hi, def; void (*set)(Band&, float); };
#define M(k, sfx, lo, hi, def, stmt) {k, sfx, lo, hi, def, [](Band &b, float v) { stmt; }}
static const Mbx MBX[] = {
    M("knees", "knee", 0, 12, 0, b.knee = v * 0.1151293f), M("kneeMultis", "kneemult", 0, 4, 2, b.knee_multi = v),
    M("attacks", "attack", 0.001f, 0.1f, 0.01f, b.attack = v), M("maxAttacks", "maxattack", 0.001f, 0.1f, 0.08f, b.max_attack = v),
    M("releases", "release", 0.005f, 0.5f, 0.1f, b.release = v), M("maxReleases", "maxrelease", 0.005f, 0.5f, 0.5f, b.max_release = v),
    M("crests", "crest", 0.005f, 0.3f, 0.1f, b.crest = v), M("adapts", "adapt", 1, 16, 4, b.adapt = v),
    M("kneeAutos", "autoknee", 0, 1, 1, b.knee_auto = v > 0.5f), M("gainAutos", "autogain", 0, 1, 1, b.gain_auto = v > 0.5f),
    M("attackAutos", "autoattack", 0, 1, 1, b.attack_auto = v > 0.5f), M("releaseAutos", "autorelease", 0, 1, 1, b.release_auto = v > 0.5f),
    M("noClips", "noclip", 0, 1, 1, b.no_clip = v > 0.5f),
};
static std::vector<Ctl> &table() {
    static std::vector<Ctl> t;
    if (!t.empty()) return t;
    int tab = 0;
    auto S = [&](std::string n, float lo, float hi, float d, std::function<void(P&, float)> f, bool whole = false) { t.push_back({tab, n, lo, hi, d, false, whole, f}); };
    auto I = [&](std::string n, int lo, int hi, int d, std::function<void(P&, float)> f) { S(n, lo, hi, d, f, true); };
    auto B = [&](std::string n, bool d, std::function<void(P&, float)> f) { t.push_back({tab, n, 0, 1, float(d), true, true, f}); };
#define F(field) [](P &p, float v) { p.field = v; }
#define W(field) [](P &p, float v) { p.field = static_cast<decltype(p.field)>(lroundf(v)); }
#define ON(field) [](P &p, float v) { p.field = v > 0.5f; }
    tab = 0;
    S("Volume", 0.01f, 2, 1, F(master_limiter.output_volume));
    S("Pan", -1, 1, 0, F(master_limiter.channel_pan));
    S("Limit", 0.3f, 1, 1, F(master_limiter.threshold));
    B("Auto gain (AGC)", false, ON(playback_gain_control.enable));
    S("AGC strength", 0.5f, 3, 1, F(playback_gain_control.strength));
    S("AGC max gain", 1, 10, 2, F(playback_gain_control.max_gain));
    S("AGC ceiling", 0.3f, 1, 1, F(playback_gain_control.output_threshold));
    B("LUFS targeting", false, ON(lufs.enable));
    S("LUFS target", -24, -8, -14, F(lufs.target));
    S("LUFS max dB", 0, 12, 6, F(lufs.max_gain));
    I("LUFS speed", 0, 2, 1, W(lufs.speed));
    B("Speaker optimize", false, ON(speaker_correction.enable));
    S("Input preamp dB", -24, 12, 0, [](P &, float) {});
    tab = 1;
    B("Bass", true, ON(bass.enable));
    I("Bass mode", 0, 2, 0, W(bass.mode));
    I("Bass Hz", 15, 150, 55, W(bass.frequency));
    S("Bass gain", 0.5f, 10, 2.4f, F(bass.gain));
    B("Bass anti-pop", false, ON(bass.anti_pop));
    B("Clarity", true, ON(clarity.enable));
    I("Clarity mode", 0, 2, 0, W(clarity.mode));
    S("Clarity gain", 0, 4.5f, 1.35f, F(clarity.gain));
    B("Tube sim", false, ON(tube_simulator.enable));
    I("Tube model", 0, 2, 0, W(tube_simulator.model));
    S("Tube drive", 0, 1, 0.5f, F(tube_simulator.drive));
    S("Tube mix", 0, 1, 0.3f, F(tube_simulator.mix));
    B("AnalogX", false, ON(analog_x.enable));
    I("AnalogX level", 0, 2, 0, W(analog_x.mode));
    B("Spectrum ext", false, ON(spectrum_extension.enable));
    I("VSE Hz", 2200, 8200, 7600, W(spectrum_extension.strength));
    S("VSE exciter", 0, 6, 1, F(spectrum_extension.exciter));
    tab = 2;
    B("Bass mono", false, ON(bass_mono.enable));
    I("Mono mode", 0, 2, 0, W(bass_mono.mode));
    I("Mono Hz", 15, 150, 55, W(bass_mono.frequency));
    S("Mono gain", 0.5f, 10, 1, F(bass_mono.gain));
    B("Psycho bass", false, ON(psychoacoustic_bass.enable));
    I("Psy cutoff Hz", 60, 150, 90, W(psychoacoustic_bass.cutoff));
    S("Psy intensity", 0, 1, 0.5f, F(psychoacoustic_bass.intensity));
    I("Psy harmonics", 2, 5, 3, W(psychoacoustic_bass.harmonic_order));
    S("Psy original", 0, 1, 1, F(psychoacoustic_bass.original_level));
    B("Dynamic system", false, ON(dynamic_system.enable));
    I("DS X low", 0, 2400, 100, W(dynamic_system.x_coeff_low));
    I("DS X high", 0, 12000, 5600, W(dynamic_system.x_coeff_high));
    I("DS Y low", 0, 200, 40, W(dynamic_system.y_coeff_low));
    I("DS Y high", 0, 300, 80, W(dynamic_system.y_coeff_high));
    S("DS side low", 0, 1, 0.5f, F(dynamic_system.side_gain_low));
    S("DS side high", 0, 1, 0.5f, F(dynamic_system.side_gain_high));
    S("DS strength", 0, 1, 0.5f, F(dynamic_system.strength));
    tab = 3;
    B("Field surround", false, ON(field_surround.enable));
    S("FS widening", 0, 8, 1, F(field_surround.widening));
    S("FS mid image", 1, 2, 1.3f, F(field_surround.mid_image));
    I("FS depth", 200, 950, 200, W(field_surround.depth));
    B("Diff surround", false, ON(diff_surround.enable));
    S("Diff delay ms", 1, 20, 5, F(diff_surround.delay));
    B("Diff reverse", false, ON(diff_surround.reverse));
    S("Diff mix", 0, 1, 1, F(diff_surround.wet_dry_mix));
    S("Diff lowpass", 0, 20000, 0, F(diff_surround.lp_cutoff));
    B("Stereo imager", false, ON(stereo_imager.enable));
    S("Low width", 0, 2, 1, F(stereo_imager.low_width));
    S("Mid width", 0, 2, 1, F(stereo_imager.mid_width));
    S("High width", 0, 2, 1, F(stereo_imager.high_width));
    S("Low split Hz", 80, 400, 200, F(stereo_imager.low_crossover));
    S("High split Hz", 2000, 8000, 4000, F(stereo_imager.high_crossover));
    B("Headphone surr+", false, ON(headphone_surround.enable));
    I("VHE level", 0, 4, 0, W(headphone_surround.quality));
    B("CURe crossfeed", false, ON(cure.enable));
    I("CURe preset", 0, 2, 0, W(cure.crossfeed_preset));
    tab = 4;
    B("Reverb", false, ON(reverb.enable));
    S("Room size", 0, 1, 0.3f, F(reverb.room_size));
    S("Width", 0, 1, 0.5f, F(reverb.width));
    S("Damping", 0, 1, 0.5f, F(reverb.damp));
    S("Wet", 0, 1, 0.2f, F(reverb.wet));
    S("Dry", 0, 1, 0.8f, F(reverb.dry));
    tab = 5;
    B("FET compressor", false, ON(fet_compressor.enable));
    S("Threshold dB", -48, 0, -18, [](P &p, float v) { p.fet_compressor.threshold = db(v); });
    S("Ratio", 0, 2, 0.5f, [](P &p, float v) { p.fet_compressor.ratio = -v; });
    S("Knee dB", 0, 12, 0, [](P &p, float v) { p.fet_compressor.knee = db(v); });
    B("Auto knee", true, ON(fet_compressor.knee_auto));
    S("Gain dB", 0, 24, 0, [](P &p, float v) { p.fet_compressor.gain = db(v); });
    B("Auto gain", true, ON(fet_compressor.gain_auto));
    S("Attack s", 0.001f, 0.1f, 0.01f, F(fet_compressor.attack));
    B("Auto attack", true, ON(fet_compressor.attack_auto));
    S("Release s", 0.005f, 0.5f, 0.1f, F(fet_compressor.release));
    B("Auto release", true, ON(fet_compressor.release_auto));
    S("Knee multi", 0, 4, 2, F(fet_compressor.knee_multi));
    S("Max attack s", 0.001f, 0.1f, 0.08f, F(fet_compressor.max_attack));
    S("Max release s", 0.005f, 0.5f, 0.5f, F(fet_compressor.max_release));
    S("Crest s", 0.005f, 0.3f, 0.1f, F(fet_compressor.crest));
    S("Adapt s", 1, 16, 4, F(fet_compressor.adapt));
    B("No clip", true, ON(fet_compressor.no_clip));
    tab = 6;
    B("Multiband comp", false, ON(multiband_compressor.enable));
    for (int i = 0; i < 5; i++) {
        std::string n = "B" + std::to_string(i + 1) + " ";
        B(n + "on", true, [i](P &p, float v) { p.multiband_compressor.bands[i].enable = v > 0.5f; });
        S(n + "thresh dB", -48, 0, -18, [i](P &p, float v) { p.multiband_compressor.bands[i].threshold = db(v); });
        S(n + "ratio", 0, 2, 0.5f, [i](P &p, float v) { p.multiband_compressor.bands[i].ratio = -v; });
        S(n + "gain dB", 0, 24, 0, [i](P &p, float v) { p.multiband_compressor.bands[i].gain = db(v); });
    }
    tab = 7;
    B("Dynamic EQ", false, ON(dynamic_eq.enable));
    const float hz[5] = {60, 250, 1000, 4000, 12000};
    for (int i = 0; i < 5; i++) {
        std::string n = "D" + std::to_string(i + 1) + " ";
        S(n + "Hz", 20, 20000, hz[i], [i](P &p, float v) { p.dynamic_eq.bands[i].frequency = v; });
        S(n + "gain dB", -12, 12, 0, [i](P &p, float v) { p.dynamic_eq.bands[i].gain = v; });
        S(n + "thresh dB", -80, 0, -30, [i](P &p, float v) { p.dynamic_eq.bands[i].threshold = v; });
        S(n + "Q", 0.5f, 8, 1, [i](P &p, float v) { p.dynamic_eq.bands[i].q = v; });
    }
    tab = -1;
    tab = 0;
    B("Preset equalizer", false, ON(equalizer.enable));
    tab = -1;
    I("EQ band count", 10, 31, 10, W(equalizer.band_count));
    for (int i = 0; i < 31; i++) S("EQ " + std::to_string(i + 1), -12, 12, 0, [i](P &p, float v) { p.equalizer.band_levels[i] = v; });
    I("DEQ bands", 1, 10, 5, W(dynamic_eq.band_count));
    for (int i = 5; i < 10; i++) {
        std::string n = "D" + std::to_string(i + 1) + " ";
        S(n + "Hz", 20, 20000, 1000, [i](P &p, float v) { p.dynamic_eq.bands[i].frequency = v; });
        S(n + "gain dB", -12, 12, 0, [i](P &p, float v) { p.dynamic_eq.bands[i].gain = v; });
        S(n + "thresh dB", -80, 0, -30, [i](P &p, float v) { p.dynamic_eq.bands[i].threshold = v; });
        S(n + "Q", 0.5f, 8, 1, [i](P &p, float v) { p.dynamic_eq.bands[i].q = v; });
    }
    for (int i = 0; i < 10; i++) {
        std::string n = "D" + std::to_string(i + 1) + " ";
        S(n + "attack", 1, 100, 10, [i](P &p, float v) { p.dynamic_eq.bands[i].attack = v; });
        S(n + "release", 10, 500, 100, [i](P &p, float v) { p.dynamic_eq.bands[i].release = v; });
        I(n + "type", 0, 2, 0, [i](P &p, float v) { p.dynamic_eq.bands[i].filter_type = int(lroundf(v)); });
    }
    const float split[4] = {120, 500, 2000, 8000};
    for (int i = 0; i < 4; i++) S("MB split " + std::to_string(i + 1), 20, 20000, split[i], [i](P &p, float v) { p.multiband_compressor.crossover_frequencies[i] = v; });
    for (int i = 0; i < 5; i++) for (auto &m : MBX) {
        auto set = m.set;
        S("B" + std::to_string(i + 1) + " " + m.suffix, m.lo, m.hi, m.def, [i, set](P &p, float v) { set(p.multiband_compressor.bands[i], v); });
    }
    return t;
}

static int preampIndex() { static int i = [] { for (size_t k = 0; k < table().size(); k++) if (table()[k].name == "Input preamp dB") return int(k); return 0; }(); return i; }

static P makeParams(const std::vector<float> &v) {
    P p;
    p.multiband_compressor.band_count = 5;
    p.multiband_compressor.crossover_frequencies = {120, 500, 2000, 8000};
    for (auto &b : p.multiband_compressor.bands) {
        b.knee_auto = b.attack_auto = b.release_auto = b.no_clip = true;
        b.attack = 0.01f; b.release = 0.1f; b.knee_multi = 2; b.max_attack = 0.08f; b.max_release = 0.5f; b.crest = 0.1f; b.adapt = 4;
    }
    p.dynamic_eq.band_count = 5;
    for (auto &b : p.dynamic_eq.bands) { b.attack = 10; b.release = 100; }
    for (size_t i = 0; i < v.size(); i++) table()[i].set(p, v[i]);
    return p;
}

#include "preset.h"

struct Plugin {
    AEffect fx{};
    ViPER engine;
    std::vector<std::atomic<float>> n;  // normalized 0..1
    std::vector<float> buf, vals;
    std::atomic<bool> dirty{true};
    float gain = 1.0f;
    bool fresh = true;
    HostCb host = nullptr;
#ifdef _WIN32
    HWND panel = nullptr, tabs[8] = {};
    int tab = 0;
    std::vector<HWND> ctl, lab, title;
    HWND eqCount = nullptr, eqPrev = nullptr, eqNext = nullptr;
    int eqPage = 0;
#endif
    Plugin() : n(table().size()), vals(table().size()) {
        for (size_t i = 0; i < n.size(); i++) { auto &c = table()[i]; n[i] = (c.def - c.lo) / (c.hi - c.lo); }
        buf.reserve(8192); setRate(48000);
    }
    float value(int i) { auto &c = table()[i]; float v = c.lo + n[i] * (c.hi - c.lo); return c.whole ? std::round(v) : v; }
    void apply() { gain = std::pow(10.0f, value(preampIndex()) / 20.0f); for (size_t i = 0; i < n.size(); i++) vals[i] = value(i); engine.ApplyParams(makeParams(vals)); }
    void setRate(uint32_t r) { engine.SetSamplingRate(r); engine.ResetAllEffects(); dirty = true; fresh = true; }
};
static void process(AEffect *e, float **in, float **out, int32_t frames) {
    Plugin *p = static_cast<Plugin*>(e->object);
    if (p->dirty.exchange(false)) p->apply();
    if (p->fresh) { // let compressors settle on silence, as they have on a phone before music starts
        p->fresh = false;
        bool comp = false;
        for (size_t i = 0; i < table().size(); i++)
            if ((table()[i].name == "FET compressor" || table()[i].name == "Multiband comp") && p->n[i] > 0.5f) comp = true;
        for (int k = 0; comp && k < 400; k++) { p->buf.assign(2048, 0.0f); p->engine.Process(p->buf, 1024); }
    }
    for (int32_t done = 0; done < frames;) {
        int32_t n = std::min(frames - done, 4096);
        p->buf.resize(n * 2);
        for (int32_t i = 0; i < n; i++) {
            p->buf[i * 2] = in[0][done + i] * p->gain;
            p->buf[i * 2 + 1] = in[1][done + i] * p->gain;
        }
        p->engine.Process(p->buf, n);
        for (int32_t i = 0; i < n; i++) {
            out[0][done + i] = p->buf[i * 2];
            out[1][done + i] = p->buf[i * 2 + 1];
        }
        done += n;
    }
}

#ifdef _WIN32
extern "C" IMAGE_DOS_HEADER __ImageBase;
static std::string shown(float v) {
    char t[32];
    snprintf(t, sizeof t, "%.3f", v);
    std::string s = t;
    s.erase(s.find_last_not_of('0') + 1);
    if (!s.empty() && s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}
static void showTab(Plugin *p);
static int eqFirst() { static int i = [] { for (size_t k = 0; k < table().size(); k++) if (table()[k].name == "EQ 1") return int(k); return 0; }(); return i; }
static bool isEq(int i) { return i >= eqFirst() && i < eqFirst() + 31; }
// vertical EQ sliders have their maximum at the top
static void setPos(Plugin *p, int i) {
    float n = p->n[i];
    SendMessageA(p->ctl[i], TBM_SETPOS, TRUE, int((isEq(i) ? 1.0f - n : n) * 1000 + 0.5f));
}
static void refresh(Plugin *p, int i) {
    auto &c = table()[i];
    if (!p->ctl[i]) return;
    if (c.toggle) { SendMessageA(p->ctl[i], BM_SETCHECK, p->n[i] > 0.5f, 0); return; }
    SetWindowTextA(p->lab[i], shown(p->value(i)).c_str());
}
// slider position (0..1000) to a round value
static float snapped(int i, float n) {
    auto &c = table()[i];
    float range = c.hi - c.lo, step = range <= 0.5f ? 0.001f : range <= 5 ? 0.01f : range <= 50 ? 0.1f : range <= 2000 ? 1.0f : 10.0f;
    float v = std::round((c.lo + n * range) / step) * step;
    return (std::min(c.hi, std::max(c.lo, v)) - c.lo) / range;
}
static void changed(Plugin *p, int i, float v) {
    p->n[i] = v; p->dirty = true; refresh(p, i);
    if (p->host) p->host(&p->fx, 0, i, 0, nullptr, v);
}
static void setAll(Plugin *p, const std::vector<float> &n) {
    for (size_t i = 0; i < n.size(); i++) if (int(i) != preampIndex()) p->n[i] = n[i];
    p->dirty = true;
    for (size_t i = 0; i < n.size(); i++) {
        if (p->ctl[i] && !table()[i].toggle) setPos(p, int(i));
        refresh(p, i);
    }
    showTab(p);
    if (p->host) p->host(&p->fx, 0, 0, 0, nullptr, p->n[0]);
}
static std::wstring presetDir() {
    const wchar_t *a = _wgetenv(L"APPDATA");
    std::wstring d = std::wstring(a ? a : L".") + L"\\ViPERFull";
    CreateDirectoryW(d.c_str(), nullptr);
    d += L"\\presets";
    CreateDirectoryW(d.c_str(), nullptr);
    return d;
}
static std::string readFile(const std::wstring &path) {
    FILE *f = _wfopen(path.c_str(), L"rb");
    if (!f) throw std::runtime_error("could not open the file");
    std::string text; char b[4096]; size_t got;
    while ((got = fread(b, 1, sizeof b, f)) > 0 && text.size() < (1u << 20)) text.append(b, got);
    fclose(f);
    return text;
}
static void writeFile(const std::wstring &path, const std::string &text) {
    FILE *f = _wfopen(path.c_str(), L"wb");
    if (!f) throw std::runtime_error("could not write the file");
    bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    if (fclose(f) || !ok) throw std::runtime_error("could not write the file");
}
static std::string current(Plugin *p) {
    std::vector<float> v;
    for (size_t i = 0; i < p->n.size(); i++) v.push_back(p->value(i));
    return exportPreset(v, "Equalizer APO preset");
}
static void load(Plugin *p, const std::string &text) {
    std::string note;
    setAll(p, importPreset(text, note));
    if (!note.empty()) MessageBoxA(p->panel, note.c_str(), "Preset loaded", MB_OK);
}
// id: 1 import a file (and keep it in the menu), 2 save, 3 reset
static void footer(Plugin *p, int id) {
    if (id == 3) {
        std::vector<float> d;
        for (auto &c : table()) d.push_back((c.def - c.lo) / (c.hi - c.lo));
        if (MessageBoxA(p->panel, "Reset every setting to default?", "ViPER", MB_YESNO) == IDYES) setAll(p, d);
        return;
    }
    try {
        std::wstring dir = presetDir();
        wchar_t path[MAX_PATH] = L"";
        OPENFILENAMEW o{};
        o.lStructSize = sizeof o; o.hwndOwner = p->panel; o.lpstrFile = path; o.nMaxFile = MAX_PATH;
        o.lpstrFilter = L"ViPER preset (*.vpreset, *.json)\0*.vpreset;*.json\0"; o.lpstrDefExt = L"vpreset";
        if (id == 2) o.lpstrInitialDir = dir.c_str();
        o.Flags = OFN_NOCHANGEDIR | (id == 1 ? OFN_FILEMUSTEXIST : OFN_OVERWRITEPROMPT);
        if (!(id == 1 ? GetOpenFileNameW(&o) : GetSaveFileNameW(&o))) return;
        if (id == 2) { writeFile(path, current(p)); return; }
        std::string text = readFile(path);
        load(p, text); // throws before anything is stored if it is not a preset
        std::wstring dest = dir + L"\\" + (path + o.nFileOffset);
        if (lstrcmpiW(dest.c_str(), path) == 0) return;
        if (GetFileAttributesW(dest.c_str()) != INVALID_FILE_ATTRIBUTES &&
            MessageBoxA(p->panel, "A saved preset has this name. Replace it?", "ViPER", MB_YESNO) != IDYES) return;
        writeFile(dest, text);
    } catch (const std::exception &e) { MessageBoxA(p->panel, e.what(), "Preset error", MB_ICONERROR); }
}
static std::vector<std::wstring> savedPresets() {
    std::vector<std::wstring> out;
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileW((presetDir() + L"\\*").c_str(), &d);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring n = d.cFileName;
        size_t dot = n.rfind(L'.');
        if (dot == std::wstring::npos || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (!lstrcmpiW(n.c_str() + dot, L".vpreset") || !lstrcmpiW(n.c_str() + dot, L".json")) out.push_back(n);
    } while (out.size() < 100 && FindNextFileW(h, &d));
    FindClose(h);
    std::sort(out.begin(), out.end());
    return out;
}
// action: 0 load, 1 overwrite with current settings, 2 remove
static void savedAction(Plugin *p, const std::wstring &name, int action) {
    try {
        std::wstring path = presetDir() + L"\\" + name;
        if (action == 0) load(p, readFile(path));
        else if (MessageBoxW(p->panel, ((action == 1 ? L"Overwrite " : L"Remove ") + name + L"?").c_str(), L"ViPER", MB_YESNO) == IDYES) {
            if (action == 1) writeFile(path, current(p));
            else if (!DeleteFileW(path.c_str())) throw std::runtime_error("could not remove the preset");
        }
    } catch (const std::exception &e) { MessageBoxA(p->panel, e.what(), "Preset error", MB_ICONERROR); }
}
static void typed(Plugin *p, int i) {
    if (!SendMessageA(p->lab[i], EM_GETMODIFY, 0, 0)) return;
    char t[32] = "";
    GetWindowTextA(p->lab[i], t, sizeof t);
    for (char *q = t; *q; q++) if (*q == ',') *q = '.';
    char *end = t;
    float v = std::strtof(t, &end);
    auto &c = table()[i];
    if (end == t || !std::isfinite(v)) { refresh(p, i); return; } // not a number
    v = std::min(c.hi, std::max(c.lo, v));
    if (c.whole) v = std::round(v);
    float n = (v - c.lo) / (c.hi - c.lo);
    p->n[i] = n;
    setPos(p, i);
    changed(p, i, n);
}
static LRESULT CALLBACK editProc(HWND w, UINT m, WPARAM wp, LPARAM lp, UINT_PTR id, DWORD_PTR data) {
    if (m == WM_GETDLGCODE) return DLGC_WANTALLKEYS;
    if (m == WM_KEYDOWN && wp == VK_RETURN) { typed(reinterpret_cast<Plugin*>(data), int(id)); return 0; }
    if (m == WM_CHAR && wp == VK_RETURN) return 0;
    return DefSubclassProc(w, m, wp, lp);
}
static int eqBands(Plugin *p) {
    for (size_t k = 0; k < table().size(); k++)
        if (table()[k].name == "EQ band count") {
            int c = int(p->value(int(k)));
            if (c == 10 || c == 15 || c == 25 || c == 31) return c;
        }
    return 10;
}
static void showTab(Plugin *p) {
    static const float f10[] = {31,62,125,250,500,1000,2000,4000,8000,16000};
    static const float f15[] = {25,40,63,100,160,250,400,630,1000,1600,2500,4000,6300,10000,16000};
    static const float f25[] = {20,31.5f,40,50,80,100,125,160,250,315,400,500,800,1000,1250,1600,2500,3150,4000,5000,8000,10000,12500,16000,20000};
    static const float f31[] = {20,25,31.5f,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000};
    int cur = p->tab, bands = eqBands(p);
    const float *f = bands == 31 ? f31 : bands == 25 ? f25 : bands == 15 ? f15 : f10;
    p->eqPage = std::min(p->eqPage, (bands - 1) / 10);
    for (int i = 0; i < int(p->ctl.size()); i++) {
        bool on = table()[i].tab == cur;
        if (isEq(i)) {
            int b = i - eqFirst();
            on = cur == 0 && b < bands && b / 10 == p->eqPage;
            if (b < bands && p->title[i]) {
                char t[16];
                if (f[b] < 1000) snprintf(t, sizeof t, "%g", f[b]); else snprintf(t, sizeof t, "%gk", f[b] / 1000);
                SetWindowTextA(p->title[i], t);
            }
        }
        int s = on ? SW_SHOW : SW_HIDE;
        if (p->ctl[i]) ShowWindow(p->ctl[i], s);
        if (p->lab[i]) ShowWindow(p->lab[i], s);
        if (p->title[i]) ShowWindow(p->title[i], s);
    }
    char t[32];
    snprintf(t, sizeof t, "EQ bands: %d", bands);
    SetWindowTextA(p->eqCount, t);
    for (HWND w : {p->eqCount, p->eqPrev, p->eqNext}) ShowWindow(w, cur == 0 ? SW_SHOW : SW_HIDE);
    EnableWindow(p->eqPrev, p->eqPage > 0);
    EnableWindow(p->eqNext, p->eqPage < (bands - 1) / 10);
}
// Presets: every control goes back to default, then these overrides apply.
struct Preset { const char *title; std::vector<std::pair<const char*, float>> set; };
static const std::vector<Preset> PRESETS = {
    {"Bass boost", {{"Bass gain", 3.5f}, {"Clarity gain", 1.0f}}},
    {"Clear vocals", {{"Bass", 0}, {"Clarity gain", 2.2f}}},
    {"Warm tube", {{"Tube sim", 1}, {"Clarity gain", 0.8f}, {"Bass gain", 1.8f}}},
    {"Spacious", {{"Stereo imager", 1}, {"Mid width", 1.15f}, {"High width", 1.4f}, {"Reverb", 1}, {"Wet", 0.1f}, {"Dry", 0.9f}}},
};
static void loadValues(Plugin *p, const std::vector<std::pair<std::string, float>> &set) {
    for (size_t i = 0; i < p->n.size(); i++) {
        auto &c = table()[i];
        float v = c.def;
        for (auto &kv : set) if (kv.first == c.name && std::isfinite(kv.second)) v = std::min(c.hi, std::max(c.lo, kv.second));
        if (int(i) != preampIndex()) p->n[i] = (v - c.lo) / (c.hi - c.lo);
        if (p->ctl[i] && !c.toggle) setPos(p, int(i));
        refresh(p, i);
    }
    p->dirty = true;
    showTab(p);
    if (p->host) p->host(&p->fx, 0, 0, 0, nullptr, p->n[0]); // tell the editor to save
}
static void presetMenu(Plugin *p, HWND button) {
    HMENU m = CreatePopupMenu();
    for (size_t i = 0; i < PRESETS.size(); i++) AppendMenuA(m, MF_STRING, i + 1, PRESETS[i].title);
    AppendMenuA(m, MF_SEPARATOR, 0, nullptr);
    std::vector<std::wstring> saved = savedPresets();
    for (size_t i = 0; i < saved.size(); i++) {
        HMENU sub = CreatePopupMenu();
        AppendMenuA(sub, MF_STRING, 1000 + i * 3, "Load");
        AppendMenuA(sub, MF_STRING, 1001 + i * 3, "Overwrite with current settings");
        AppendMenuA(sub, MF_STRING, 1002 + i * 3, "Remove");
        std::wstring title = saved[i].substr(0, saved[i].rfind(L'.'));
        AppendMenuW(m, MF_POPUP, reinterpret_cast<UINT_PTR>(sub), title.c_str());
    }
    if (!saved.empty()) AppendMenuA(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuA(m, MF_STRING, 100, "Save preset...");
    AppendMenuA(m, MF_STRING, 101, "Load preset...");
    RECT r; GetWindowRect(button, &r);
    int id = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN, r.left, r.top, 0, p->panel, nullptr);
    DestroyMenu(m);
    if (id >= 1000) savedAction(p, saved[(id - 1000) / 3], (id - 1000) % 3);
    else if (id == 100 || id == 101) footer(p, id == 100 ? 2 : 1);
    else if (id > 0) {
        std::vector<std::pair<std::string, float>> set;
        for (auto &kv : PRESETS[id - 1].set) set.push_back({kv.first, kv.second});
        loadValues(p, set);
    }
}
// dark flat buttons; the selected tab gets an accent line
static void drawButton(Plugin *p, DRAWITEMSTRUCT *d) {
    bool tab = d->CtlID >= 700 && d->CtlID < 708, chosen = tab && int(d->CtlID) - 700 == p->tab;
    auto fill = [&](RECT r, COLORREF c) { HBRUSH b = CreateSolidBrush(c); FillRect(d->hDC, &r, b); DeleteObject(b); };
    fill(d->rcItem, d->itemState & ODS_SELECTED ? RGB(80, 80, 80) : chosen ? RGB(58, 58, 58) : tab ? RGB(32, 32, 32) : RGB(62, 62, 62));
    if (chosen) { RECT r = d->rcItem; r.top = r.bottom - 3; fill(r, RGB(0, 190, 160)); }
    char t[64] = "";
    GetWindowTextA(d->hwndItem, t, sizeof t);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, d->itemState & ODS_DISABLED ? RGB(120, 120, 120) : tab && !chosen ? RGB(180, 180, 180) : RGB(245, 245, 245));
    DrawTextA(d->hDC, t, -1, &d->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}
static LRESULT CALLBACK wndProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    Plugin *p = reinterpret_cast<Plugin*>(GetWindowLongPtrA(w, GWLP_USERDATA));
    static HBRUSH bg = CreateSolidBrush(RGB(40, 40, 40));
    if (m == WM_ERASEBKGND) { RECT rc; GetClientRect(w, &rc); FillRect(reinterpret_cast<HDC>(wp), &rc, bg); return 1; }
    static HBRUSH field = CreateSolidBrush(RGB(24, 24, 24));
    if (m == WM_CTLCOLOREDIT) {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetTextColor(dc, RGB(245, 245, 245)); SetBkColor(dc, RGB(24, 24, 24));
        return reinterpret_cast<LRESULT>(field);
    }
    if (m == WM_CTLCOLORSTATIC || m == WM_CTLCOLORBTN || m == WM_CTLCOLOREDIT) {
        HDC dc = reinterpret_cast<HDC>(wp);
        SetTextColor(dc, RGB(240, 240, 240)); SetBkColor(dc, RGB(40, 40, 40));
        return reinterpret_cast<LRESULT>(bg);
    }
    if (p && m == WM_COMMAND && LOWORD(wp) == 900) { presetMenu(p, reinterpret_cast<HWND>(lp)); return 0; }
    if (p && m == WM_COMMAND && LOWORD(wp) == 901) { footer(p, 3); return 0; }
    if (p && m == WM_COMMAND && LOWORD(wp) >= 800 && LOWORD(wp) <= 802) {
        if (LOWORD(wp) == 800) {
            int b = eqBands(p), next = b == 10 ? 15 : b == 15 ? 25 : b == 25 ? 31 : 10;
            for (size_t k = 0; k < table().size(); k++)
                if (table()[k].name == "EQ band count") changed(p, int(k), (next - table()[k].lo) / (table()[k].hi - table()[k].lo));
            p->eqPage = 0;
        } else p->eqPage += LOWORD(wp) == 801 ? -1 : 1;
        showTab(p);
        return 0;
    }
    if (p && m == WM_COMMAND && HIWORD(wp) == EN_KILLFOCUS) {
        for (size_t i = 0; i < p->lab.size(); i++) if (p->lab[i] && reinterpret_cast<HWND>(lp) == p->lab[i]) typed(p, int(i));
        return 0;
    }
    if (p && m == WM_COMMAND && LOWORD(wp) >= 700 && LOWORD(wp) < 708) {
        p->tab = LOWORD(wp) - 700;
        showTab(p);
        for (HWND t : p->tabs) InvalidateRect(t, nullptr, TRUE);
        return 0;
    }
    if (p && (m == WM_HSCROLL || m == WM_VSCROLL || m == WM_COMMAND)) {
        for (size_t i = 0; i < p->ctl.size(); i++) if (p->ctl[i] && reinterpret_cast<HWND>(lp) == p->ctl[i]) {
            float v = table()[i].toggle ? float(SendMessageA(p->ctl[i], BM_GETCHECK, 0, 0) == BST_CHECKED)
                                        : snapped(int(i), isEq(int(i)) ? 1.0f - SendMessageA(p->ctl[i], TBM_GETPOS, 0, 0) / 1000.0f
                                                                : SendMessageA(p->ctl[i], TBM_GETPOS, 0, 0) / 1000.0f);
            changed(p, i, v);
        }
        return 0;
    }
    if (p && m == WM_DRAWITEM) { drawButton(p, reinterpret_cast<DRAWITEMSTRUCT*>(lp)); return TRUE; }
    return DefWindowProcA(w, m, wp, lp);
}
static void openPanel(Plugin *p, HWND parent) {
    HINSTANCE h = reinterpret_cast<HINSTANCE>(&__ImageBase);
    INITCOMMONCONTROLSEX ic{sizeof ic, ICC_BAR_CLASSES | ICC_TAB_CLASSES};
    InitCommonControlsEx(&ic);
    WNDCLASSA wc{};
    wc.lpfnWndProc = wndProc; wc.hInstance = h; wc.lpszClassName = "ViPERFullPanel8";
    wc.hbrBackground = nullptr;
    RegisterClassA(&wc);
    static HFONT font = CreateFontA(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
    auto make = [&](const char *cls, const char *text, DWORD style, int x, int y, int cx, int cy, HWND par) {
        HWND w = CreateWindowA(cls, text, WS_CHILD | WS_VISIBLE | style, x, y, cx, cy, par, nullptr, h, nullptr);
        SendMessageA(w, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return w;
    };
    p->panel = make(wc.lpszClassName, "", WS_CLIPCHILDREN, 0, 0, 760, 460, parent);
    SetWindowLongPtrA(p->panel, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(p));
    for (int i = 0; i < 8; i++) {
        p->tabs[i] = make("BUTTON", TABS[i], BS_OWNERDRAW, i * 95, 0, 95, 30, p->panel);
        SetWindowLongPtrA(p->tabs[i], GWLP_ID, 700 + i);
    }
    size_t count = table().size();
    p->ctl.assign(count, nullptr); p->lab.assign(count, nullptr); p->title.assign(count, nullptr);
    int row[8] = {};
    for (size_t i = 0; i < count; i++) {
        auto &c = table()[i];
        if (c.tab < 0) continue;
        int r = row[c.tab]++, x = 10 + (r / 11) * 375, y = 40 + (r % 11) * 34;
        if (c.toggle) p->ctl[i] = make("BUTTON", c.name.c_str(), BS_AUTOCHECKBOX, x, y, 200, 22, p->panel);
        else {
            p->title[i] = make("STATIC", c.name.c_str(), 0, x, y + 4, 105, 20, p->panel);
            p->lab[i] = make("EDIT", "", WS_BORDER | ES_AUTOHSCROLL | WS_TABSTOP, x + 108, y + 2, 55, 22, p->panel);
            SetWindowSubclass(p->lab[i], editProc, i, reinterpret_cast<DWORD_PTR>(p));
            p->ctl[i] = make(TRACKBAR_CLASSA, "", TBS_NOTICKS, x + 168, y, 195, 28, p->panel);
            SendMessageA(p->ctl[i], TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
            SendMessageA(p->ctl[i], TBM_SETPOS, TRUE, int(p->n[i] * 1000 + 0.5f));
        }
        SetWindowTheme(p->ctl[i], L"", L""); // classic drawing, so our colours apply
        if (p->lab[i]) SetWindowTheme(p->lab[i], L"", L"");
        if (p->title[i]) SetWindowTheme(p->title[i], L"", L"");
        refresh(p, i);
    }
    auto button = [&](const char *text, int x, int id) {
        HWND b = make("BUTTON", text, BS_OWNERDRAW, x, 425, 130, 28, p->panel);
        SetWindowLongPtrA(b, GWLP_ID, id);
    };
    for (int b = 0; b < 31; b++) {
        int i = eqFirst() + b, x = 388 + (b % 10) * 36;
        p->ctl[i] = make(TRACKBAR_CLASSA, "", TBS_VERT | TBS_NOTICKS, x + 3, 172, 28, 190, p->panel);
        SendMessageA(p->ctl[i], TBM_SETRANGE, TRUE, MAKELPARAM(0, 1000));
        p->lab[i] = make("EDIT", "", WS_BORDER | ES_AUTOHSCROLL | ES_CENTER | WS_TABSTOP, x, 366, 34, 20, p->panel);
        SetWindowSubclass(p->lab[i], editProc, i, reinterpret_cast<DWORD_PTR>(p));
        p->title[i] = make("STATIC", "", SS_CENTER, x, 390, 34, 16, p->panel);
        for (HWND w : {p->ctl[i], p->lab[i], p->title[i]}) SetWindowTheme(w, L"", L"");
        setPos(p, i); refresh(p, i);
    }
    auto eqButton = [&](const char *text, int x, int w, int id) {
        HWND b = make("BUTTON", text, BS_OWNERDRAW, x, 142, w, 24, p->panel);
        SetWindowLongPtrA(b, GWLP_ID, id);
        return b;
    };
    p->eqCount = eqButton("", 388, 120, 800);
    p->eqPrev = eqButton("<", 678, 32, 801);
    p->eqNext = eqButton(">", 714, 32, 802);
    button("Presets", 10, 900);
    button("Reset to default", 150, 901);
    showTab(p);
}
#endif
struct ERect { int16_t top, left, bottom, right; };
static ERect panelRect{0, 0, 460, 760};

static intptr_t dispatch(AEffect *e, int32_t op, int32_t index, intptr_t, void *ptr, float opt) {
    Plugin *p = static_cast<Plugin*>(e->object);
    switch (op) {
        case 1: delete p; return 1;
        case 8: if (index >= 0 && index < int(p->n.size())) strcpy(static_cast<char*>(ptr), table()[index].name.c_str()); return 0;
        case 10: p->setRate(static_cast<uint32_t>(opt)); return 0;
        case 12: p->engine.ResetBuffers(); return 0;
        case 13: *static_cast<ERect**>(ptr) = &panelRect; return 1;
#ifdef _WIN32
        case 14: openPanel(p, static_cast<HWND>(ptr)); return 1;
        case 15: if (p->panel) DestroyWindow(p->panel); p->panel = nullptr; return 0;
#endif
        case 35: return 1;
        case 45: case 48: strcpy(static_cast<char*>(ptr), "ViPER Full"); return 1;
        case 47: strcpy(static_cast<char*>(ptr), "personal"); return 1;
        case 58: return 2400;
    }
    return 0;
}
static void setParam(AEffect *e, int32_t i, float v) {
    Plugin *p = static_cast<Plugin*>(e->object);
    if (i < 0 || i >= int(p->n.size())) return;
    p->n[i] = std::min(1.0f, std::max(0.0f, v)); p->dirty = true;
}
static float getParam(AEffect *e, int32_t i) {
    Plugin *p = static_cast<Plugin*>(e->object);
    return i >= 0 && i < int(p->n.size()) ? p->n[i].load() : 0.0f;
}
extern "C" 
#ifdef _WIN32
__declspec(dllexport)
#endif
 AEffect *VSTPluginMain(HostCb host) {
    Plugin *p = new Plugin();
    AEffect &f = p->fx;
    p->host = host;
    f.numParams = int(p->n.size());
    f.magic = 0x56737450;
    f.dispatcher = dispatch;
    f.process = process;
    f.processReplacing = process;
    f.setParameter = setParam;
    f.getParameter = getParam;
    f.numInputs = f.numOutputs = 2;
    f.flags = (1 << 4) | 1; // replacing, has panel
    f.ioRatio = 1;
    f.initialDelay = 256;
    f.object = p;
    f.uniqueID = 0x56504655;
    f.version = 1;
    return &f;
}
