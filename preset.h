// Phone-compatible (ViPER4Android) preset import and export.
struct Key { std::string group, key; int idx; size_t ctl; };
static std::vector<Key> &keys() {
    static std::vector<Key> k;
    if (!k.empty()) return k;
    auto &t = table();
    auto at = [&](const std::string &n) { for (size_t i = 0; i < t.size(); i++) if (t[i].name == n) return i; fprintf(stderr, "missing %s\n", n.c_str()); return size_t(0); };
    auto G = [&](const char *g, std::initializer_list<std::pair<const char*, const char*>> l) { for (auto &p : l) k.push_back({g, p.first, -1, at(p.second)}); };
    G("masterLimiter", {{"outputVolume","Volume"},{"channelPan","Pan"},{"threshold","Limit"}});
    G("playbackGainControl", {{"enable","Auto gain (AGC)"},{"strength","AGC strength"},{"maxGain","AGC max gain"},{"outputThreshold","AGC ceiling"}});
    G("lufs", {{"enable","LUFS targeting"},{"target","LUFS target"},{"maxGain","LUFS max dB"},{"speed","LUFS speed"}});
    G("speakerCorrection", {{"enable","Speaker optimize"}});
    G("bass", {{"enable","Bass"},{"mode","Bass mode"},{"frequency","Bass Hz"},{"gain","Bass gain"},{"antiPop","Bass anti-pop"}});
    G("bassMono", {{"enable","Bass mono"},{"mode","Mono mode"},{"frequency","Mono Hz"},{"gain","Mono gain"}});
    G("clarity", {{"enable","Clarity"},{"mode","Clarity mode"},{"gain","Clarity gain"}});
    G("tubeSimulator", {{"enable","Tube sim"},{"model","Tube model"},{"drive","Tube drive"},{"mix","Tube mix"}});
    G("analogX", {{"enable","AnalogX"},{"mode","AnalogX level"}});
    G("spectrumExtension", {{"enable","Spectrum ext"},{"strength","VSE Hz"},{"exciter","VSE exciter"}});
    G("psychoacousticBass", {{"enable","Psycho bass"},{"cutoff","Psy cutoff Hz"},{"intensity","Psy intensity"},{"harmonicOrder","Psy harmonics"},{"originalLevel","Psy original"}});
    G("dynamicSystem", {{"enable","Dynamic system"},{"xLow","DS X low"},{"xHigh","DS X high"},{"yLow","DS Y low"},{"yHigh","DS Y high"},{"sideGainLow","DS side low"},{"sideGainHigh","DS side high"},{"strength","DS strength"}});
    G("fieldSurround", {{"enable","Field surround"},{"widening","FS widening"},{"midImage","FS mid image"},{"depth","FS depth"}});
    G("diffSurround", {{"enable","Diff surround"},{"delay","Diff delay ms"},{"reverse","Diff reverse"},{"wetDryMix","Diff mix"},{"lpCutoff","Diff lowpass"}});
    G("stereoImager", {{"enable","Stereo imager"},{"lowWidth","Low width"},{"midWidth","Mid width"},{"highWidth","High width"},{"lowCrossover","Low split Hz"},{"highCrossover","High split Hz"}});
    G("headphoneSurround", {{"enable","Headphone surr+"},{"quality","VHE level"}});
    G("cure", {{"enable","CURe crossfeed"},{"crossfeedPreset","CURe preset"}});
    G("reverb", {{"enable","Reverb"},{"roomSize","Room size"},{"width","Width"},{"damp","Damping"},{"wet","Wet"},{"dry","Dry"}});
    G("fetCompressor", {{"enable","FET compressor"},{"threshold","Threshold dB"},{"ratio","Ratio"},{"knee","Knee dB"},{"kneeAuto","Auto knee"},{"kneeMulti","Knee multi"},{"gain","Gain dB"},{"gainAuto","Auto gain"},{"attack","Attack s"},{"attackAuto","Auto attack"},{"maxAttack","Max attack s"},{"release","Release s"},{"releaseAuto","Auto release"},{"maxRelease","Max release s"},{"crest","Crest s"},{"adapt","Adapt s"},{"noClip","No clip"}});
    G("multibandCompressor", {{"enable","Multiband comp"}});
    G("dynamicEq", {{"enable","Dynamic EQ"},{"bandCount","DEQ bands"}});
    G("equalizer", {{"enable","Preset equalizer"},{"bandCount","EQ band count"}});
    auto L = [&](const char *g, const char *key, int n, std::function<std::string(int)> name) { for (int i = 0; i < n; i++) k.push_back({g, key, i, at(name(i))}); };
    auto mb = [&](const char *key, std::string suffix) { L("multibandCompressor", key, 5, [=](int i) { return "B" + std::to_string(i + 1) + " " + suffix; }); };
    mb("bandEnables","on"); mb("thresholds","thresh dB"); mb("ratios","ratio"); mb("gains","gain dB");
    for (auto &p : MBX) mb(p.key, p.suffix);
    L("multibandCompressor", "crossovers", 4, [](int i) { return "MB split " + std::to_string(i + 1); });
    auto dq = [&](const char *key, std::string suffix) { L("dynamicEq", key, 10, [=](int i) { return "D" + std::to_string(i + 1) + " " + suffix; }); };
    dq("freqs","Hz"); dq("gains","gain dB"); dq("thresholds","thresh dB"); dq("qs","Q"); dq("attacks","attack"); dq("releases","release"); dq("filterTypes","type");
    L("equalizer", "bands", 31, [](int i) { return "EQ " + std::to_string(i + 1); });
    return k;
}
static bool isDbKey(const Key &k) {
    if (k.group == "fetCompressor") return k.key == "threshold" || k.key == "knee" || k.key == "gain";
    return k.group == "multibandCompressor" && (k.key == "thresholds" || k.key == "knees" || k.key == "gains");
}
static bool isRatio(const Key &k) { return k.key == "ratio" || k.key == "ratios"; }
// Presets older than schema 2.1 stored the phone UI's units.
static float fromOld(const Key &k, float v) {
    const std::string &g = k.group, &n = k.key;
    bool comp = g == "fetCompressor" || g == "multibandCompressor";
    if (comp) {
        if (isDbKey(k)) return db(v);
        if (isRatio(k)) return -v / 100;
        if (n.rfind("kneeMulti", 0) == 0) return v / 25;
        if (n == "adapt" || n == "adapts") return std::pow(4.0f, v / 100);
        for (const char *s : {"attack", "attacks", "maxAttack", "maxAttacks", "release", "releases", "maxRelease", "maxReleases", "crest", "crests"}) if (n == s) return v / 1000;
        return v;
    }
    if (g == "dynamicEq") return n == "qs" ? v / 100 : (n == "gains" || n == "thresholds") ? v / 10 : v;
    if (g == "lufs") return n == "target" ? v / -10 : n == "maxGain" ? v / 10 : v;
    if ((g == "bass" || g == "bassMono") && n == "frequency") return v + 15;
    if (g == "fieldSurround") return n == "depth" ? v * 75 + 200 : n == "midImage" ? v / 10 + 1 : v;
    if (n == "exciter") return v / 100 * 5.6f;
    if (g == "reverb" && (n == "roomSize" || n == "width" || n == "damp")) return v / 10;
    for (const char *s : {"outputVolume", "channelPan", "threshold", "strength", "maxGain", "outputThreshold", "wetDryMix", "lowWidth", "midWidth", "highWidth", "wet", "dry", "sideGainLow", "sideGainHigh", "intensity", "originalLevel", "gain"})
        if (n == s && g != "spectrumExtension") return v / 100;
    return v;
}
// Returns normalised control values; throws on a file that is not a preset.
static std::vector<float> importPreset(const std::string &text, std::string &note) {
    auto j = nlohmann::json::parse(text);
    if (!j.is_object() || !j.contains("schemaVersion")) throw std::runtime_error("not a ViPER preset");
    bool old = j.value("schemaVersion", 0.0) < 2.1;
    auto &t = table();
    std::vector<float> val(t.size());
    for (size_t i = 0; i < t.size(); i++) val[i] = t[i].toggle && t[i].tab >= 0 && t[i].name.rfind("Auto ", 0) && t[i].name != "No clip" && !(t[i].name[0] == 'B' && isdigit(t[i].name[1])) ? 0 : t[i].def;
    int found = 0;
    for (auto &k : keys()) {
        if (!j.contains(k.group) || !j[k.group].contains(k.key)) continue;
        auto x = j[k.group][k.key];
        if (k.idx >= 0) { if (!x.is_array() || k.idx >= int(x.size())) continue; auto e = x[k.idx]; x = e; }
        float v;
        if (x.is_boolean()) v = x.get<bool>();
        else if (x.is_number()) {
            v = x.get<float>();
            if (old) v = fromOld(k, v);
            if (isDbKey(k)) v /= db(1);
            if (isRatio(k)) v = -v;
        } else continue;
        val[k.ctl] = v; found++;
    }
    if (!found) throw std::runtime_error("no settings found in this file");
    for (const char *g : {"ddc", "convolver"}) if (j.contains(g) && j[g].value("enable", false))
        note += std::string("Skipped ") + g + ": use Equalizer APO for that.\n";
    if (j.contains("equalizer") && j["equalizer"].value("enable", false)) note += "This preset has its own equalizer on. It stacks with your AutoEq.\n";
    for (size_t i = 0; i < t.size(); i++) val[i] = std::min(1.0f, std::max(0.0f, (val[i] - t[i].lo) / (t[i].hi - t[i].lo)));
    return val;
}
static std::string exportPreset(const std::vector<float> &val, const std::string &name) {
    nlohmann::ordered_json j;
    j["schemaVersion"] = 2.1; j["name"] = name;
    auto &t = table();
    for (auto &k : keys()) {
        float v = val[k.ctl];
        if (isDbKey(k)) v = db(v);
        if (isRatio(k)) v = -v;
        nlohmann::ordered_json x;
        if (t[k.ctl].toggle) x = v > 0.5f; else if (t[k.ctl].whole) x = int(lroundf(v)); else x = v;
        if (k.idx < 0) j[k.group][k.key] = x; else j[k.group][k.key].push_back(x);
    }
    return j.dump(2);
}
