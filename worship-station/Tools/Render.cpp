// WSRender: offline checks for Worship Station without a DAW.
//   WSRender                 renders every orchestra preset to renders/ and runs the switching / routing tests
//   WSRender --ui <dir>      also writes PNG snapshots of each pack page and the controller setup
#include "../Source/StationProcessor.h"
#include "../Source/Orchestra/OrchPresets.h"

namespace
{
constexpr double rate = 48000.0;
constexpr int block = 512;

struct Ev { double t; juce::MidiMessage m; };

struct Result
{
    juce::AudioBuffer<float> audio;
    std::array<float, StationProcessor::numPacks> packPeak {};      // whole render
    std::array<float, StationProcessor::numPacks> packTailPeak {};  // last 0.5 s
    bool finite = true;
};

Result render (StationProcessor& st, std::vector<Ev> events, double seconds)
{
    std::sort (events.begin(), events.end(), [] (auto& a, auto& b) { return a.t < b.t; });
    Result r;
    auto total = (int) (seconds * rate);
    r.audio.setSize (2, total);
    r.audio.clear();
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    size_t next = 0;
    for (int i = 0; i < StationProcessor::numPacks; ++i) st.takePackPeak (i);

    for (int pos = 0; pos < total; pos += block)
    {
        auto n = juce::jmin (block, total - pos);
        midi.clear();
        while (next < events.size() && (int) (events[next].t * rate) < pos + n)
        {
            midi.addEvent (events[next].m, juce::jmax (0, (int) (events[next].t * rate) - pos));
            ++next;
        }
        juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
        st.processBlock (view, midi);
        for (int ch = 0; ch < 2; ++ch)
            r.audio.copyFrom (ch, pos, view, ch, 0, n);
        for (int i = 0; i < StationProcessor::numPacks; ++i)
        {
            auto pk = st.takePackPeak (i);
            r.packPeak[(size_t) i] = juce::jmax (r.packPeak[(size_t) i], pk);
            if (pos > total - (int) (0.5 * rate))
                r.packTailPeak[(size_t) i] = juce::jmax (r.packTailPeak[(size_t) i], pk);
        }
    }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < total; ++i)
            if (! std::isfinite (r.audio.getSample (ch, i))) r.finite = false;
    return r;
}

void writeWav (const juce::AudioBuffer<float>& audio, const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (file), rate, 2, 24, {}, 0));
    if (w != nullptr)
        w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}

juce::MidiMessage on (int note, int vel, int ch = 1) { return juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel); }
juce::MidiMessage off (int note, int ch = 1) { return juce::MidiMessage::noteOff (ch, note); }
juce::MidiMessage cc (int num, int val, int ch = 1) { return juce::MidiMessage::controllerEvent (ch, num, val); }

void chord (std::vector<Ev>& ev, double t, double len, std::initializer_list<int> notes, int vel)
{
    for (auto n : notes)
    {
        ev.push_back ({ t, on (n, vel) });
        ev.push_back ({ t + len, off (n) });
    }
}

// Up-tempo praise figure in D: stabs on the off-beats, a held chord that swells, a big accented ending.
std::vector<Ev> praisePhrase()
{
    std::vector<Ev> ev;
    chord (ev, 0.00, 0.14, { 38, 62, 66, 69 }, 122);
    chord (ev, 0.50, 0.10, { 62, 66, 69 }, 98);
    chord (ev, 0.75, 0.10, { 62, 66, 69 }, 104);
    chord (ev, 1.00, 0.14, { 43, 67, 71, 74 }, 112);
    chord (ev, 1.50, 0.10, { 67, 71, 74 }, 100);
    chord (ev, 1.75, 0.10, { 67, 71, 74 }, 106);
    chord (ev, 2.00, 1.80, { 45, 69, 73, 76 }, 118);
    chord (ev, 4.00, 2.40, { 38, 74, 78, 81 }, 127);
    return ev;
}

float db (float g) { return juce::Decibels::gainToDecibels (g, -120.0f); }

int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n";
    if (! ok) ++failures;
}

void wait (StationProcessor& st, double seconds) { render (st, {}, seconds); }
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    StationProcessor::persistSettings = false; // never touch the real controller setup
    midilearn::Map::persist = false;            // ...or the Synth / Orchestra knob mappings
    easyslots::Layout::persist = false;         // ...or the Easy page slider layouts

    auto root = juce::File::getCurrentWorkingDirectory();
    StationProcessor st;
    st.prepareToPlay (rate, block);

    auto& keys = dynamic_cast<keyspack::WorshipKeysProcessor&> (st.getPack (0));
    auto& orchestra = dynamic_cast<orch::OrchestraProcessor&> (st.getPack (2));
    // The routing tests need a Keys sound whose tail dies within a few seconds: the first patch (original grand)
    // with the pad, delay and long reverbs taken out.
    const int shortKeys = 0;
    auto setKeys = [&] (const char* id, float v) { if (auto* p = keys.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    auto useShortKeys = [&]
    {
        keys.setCurrentProgram (shortKeys);
        for (auto id : { "chorusMix", "delayMix", "hallMix", "shimmer", "comp", "drive" }) setKeys (id, 0.0f);
        setKeys ("padLevel", -60.0f);
        setKeys ("epLevel", -60.0f);
        setKeys ("revMix", 0.15f);
        setKeys ("revDecay", 1.5f);
    };
    for (int i = 0; i < 1200 && ! (keys.samplesReady() && orchestra.samplesReady()); ++i)
        juce::Thread::sleep (100);
    std::cout << keys.getSampleStatus() << "\n" << orchestra.getSampleStatus() << "\n";
    if (! orchestra.samplesReady())
        return 1;

    if (argc >= 3 && juce::String (argv[1]) == "--ui")
    {
        juce::File dir (argv[2]);
        dir.createDirectory();
        // Show the patch bar in use: a favorite Soft Prayer patch, transposed +2 by pad 3.
        for (int i = 0; i < keys.getNumPrograms(); ++i)
            if (keys.getProgramName (i) == "Soft Prayer Keys") keys.setCurrentProgram (i);
        st.toggleFavorite (0, keys.getCurrentProgram());
        st.pressPad (2);
        // The app's AUDIO / MIDI DEVICES section in CONTROLLER SETUP (a DAW plugin has none).
        juce::AudioDeviceManager devices;
        devices.initialiseWithDefaultDevices (0, 2);
        StationProcessor::testDeviceManager = &devices;
        std::unique_ptr<juce::AudioProcessorEditor> ed (st.createEditor());
        for (int p = 0; p < StationProcessor::numPacks; ++p)
        {
            st.selectPack (p);
            for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (dir.getChildFile ("station_" + StationProcessor::packNames[p].toLowerCase() + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        // An opened pedal on each pack's stage.
        std::function<stage::Pedal* (juce::Component&)> findPedal = [&] (juce::Component& c) -> stage::Pedal*
        {
            if (! c.isVisible() && &c != ed.get()) return nullptr;
            if (auto* pd = dynamic_cast<stage::Pedal*> (&c)) // the reverb pedal (it has the Type switch)
            {
                for (auto& g : pd->spec.groups)
                    for (auto& prm : g.params)
                        if (prm.id == "revType") return pd;
                return nullptr;
            }
            for (auto* child : c.getChildren())
                if (auto* pd = findPedal (*child)) return pd;
            return nullptr;
        };
        for (int p = 0; p < StationProcessor::numPacks; ++p)
        {
            st.selectPack (p);
            for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
            if (auto* pedal = findPedal (*ed); pedal != nullptr && pedal->onOpen)
            {
                pedal->onOpen();
                for (int i = 0; i < 8; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                juce::FileOutputStream os (dir.getChildFile ("station_" + StationProcessor::packNames[p].toLowerCase() + "_pedal.png"));
                os.setPosition (0); os.truncate();
                juce::PNGImageFormat().writeImageToStream (img, os);
            }
        }
        // Each pack's Easy page (9 sliders + profile bar).
        for (int p = 0; p < StationProcessor::numPacks; ++p)
        {
            st.selectPack (p);
            for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
            for (auto* c : ed->getChildren())
                if (auto* views = dynamic_cast<hw::HostedViews*> (c))
                {
                    views->setView (1);
                    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                    juce::FileOutputStream os (dir.getChildFile ("station_" + StationProcessor::packNames[p].toLowerCase() + "_easy.png"));
                    os.setPosition (0); os.truncate();
                    juce::PNGImageFormat().writeImageToStream (img, os);
                    views->setView (0);
                }
        }
        st.selectPack (0);
        for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
        for (auto* c : ed->getChildren())
            if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "CONTROLLER SETUP")
                b->triggerClick();
        for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        juce::FileOutputStream os (dir.getChildFile ("station_setup.png"));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
        std::function<juce::Viewport* (juce::Component&)> findViewport = [&] (juce::Component& c) -> juce::Viewport*
        {
            if (auto* v = dynamic_cast<juce::Viewport*> (&c)) return v;
            for (auto* child : c.getChildren())
                if (auto* v = findViewport (*child)) return v;
            return nullptr;
        };
        if (auto* vp = findViewport (*ed))
        {
            auto padsY = 330;
            for (auto* c : vp->getViewedComponent()->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "LEARN ALL 8 PADS")
                    padsY = b->getY() - 30;
            vp->setViewPosition (0, padsY); // the transpose pads section
            for (int i = 0; i < 3; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
            auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os2 (dir.getChildFile ("station_setup_pads.png"));
            os2.setPosition (0); os2.truncate();
            juce::PNGImageFormat().writeImageToStream (img2, os2);
        }
        st.toggleFavorite (0, keys.getCurrentProgram());
        st.setTranspose (0);
        std::cout << "UI snapshots -> " << dir.getFullPathName() << "\n";
        ed.reset();
        StationProcessor::testDeviceManager = nullptr;
        st.selectPack (0);
    }

    // The live STAGE views: play a chord into each pack and snapshot its stage while it sounds (the piano's keys down,
    // the synth's waveform, the orchestra sections playing).
    // Ad footage: plays a script through the Station with its editor open and records the audio plus one frame every
    // 1/30 s, so the 3D stage plays along. Script lines: "t,on,note,vel" "t,off,note" "t,param,id,value"
    // "t,program,index" "t,open,PEDAL TITLE" "t,close" "t,view,STAGE|EASY|MIXER". Writes <dir>/audio.wav and <dir>/frames/f_00000.jpg...
    if (argc >= 5 && juce::String (argv[1]) == "--promo")
    {
        juce::File script (argv[2]), dir (argv[3]);
        auto seconds = juce::String (argv[4]).getDoubleValue();
        auto scale = argc >= 6 ? juce::String (argv[5]).getFloatValue() : 1.5f;
        auto framesDir = dir.getChildFile ("frames");
        framesDir.deleteRecursively();
        framesDir.createDirectory();

        struct Cmd { double t; juce::StringArray f; };
        std::vector<Cmd> cmds;
        juce::StringArray lines;
        script.readLines (lines);
        for (auto& l : lines)
            if (l.trim().isNotEmpty())
            {
                auto f = juce::StringArray::fromTokens (l.trim(), ",", "");
                cmds.push_back ({ f[0].getDoubleValue(), f });
            }
        std::stable_sort (cmds.begin(), cmds.end(), [] (auto& a, auto& b) { return a.t < b.t; });

        st.selectPack (0);
        keys.easyView = keys.mixerView = false;
        std::unique_ptr<juce::AudioProcessorEditor> ed (st.createEditor());
        std::function<stage::StageView* (juce::Component&)> findStage = [&] (juce::Component& c) -> stage::StageView*
        {
            if (auto* s = dynamic_cast<stage::StageView*> (&c); s != nullptr && s->isVisible()) return s;
            for (auto* ch : c.getChildren())
                if (auto* s = findStage (*ch)) return s;
            return nullptr;
        };
        auto pump = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); };
        for (int i = 0; i < 10; ++i) pump (40);

        constexpr int sub = 400, perFrame = 4;      // 4 x 400 samples = 1/30 s at 48 kHz
        auto total = (int) (seconds * rate);
        juce::AudioBuffer<float> out (2, total), buf (2, sub);
        out.clear();
        size_t next = 0;
        int frame = 0;
        juce::JPEGImageFormat jpg;
        jpg.setQuality (0.93f);
        for (int pos = 0, blockNo = 0; pos < total; pos += sub, ++blockNo)
        {
            auto n = juce::jmin (sub, total - pos);
            juce::MidiBuffer midi;
            while (next < cmds.size() && (int) (cmds[next].t * rate) < pos + n)
            {
                auto& c = cmds[next++];
                auto kind = c.f[1];
                auto at = juce::jlimit (0, n - 1, (int) (c.t * rate) - pos);
                if (kind == "on") midi.addEvent (on (c.f[2].getIntValue(), c.f[3].getIntValue()), at);
                else if (kind == "off") midi.addEvent (off (c.f[2].getIntValue()), at);
                else if (kind == "param") setKeys (c.f[2].toRawUTF8(), c.f[3].getFloatValue());
                else if (kind == "program") keys.setCurrentProgram (c.f[2].getIntValue());
                else if (kind == "open") { pump (5); if (auto* s = findStage (*ed)) s->openPedal (c.f[2]); }
                else if (kind == "close") { if (auto* s = findStage (*ed)) s->closePanel(); }
                else if (kind == "view")   // clicks the patch bar's STAGE / EASY / MIXER tab
                {
                    std::function<void (juce::Component&)> click = [&] (juce::Component& comp)
                    {
                        if (auto* b = dynamic_cast<juce::TextButton*> (&comp); b != nullptr && b->getButtonText() == c.f[2] && b->isVisible())
                            b->triggerClick();
                        for (auto* ch : comp.getChildren()) click (*ch);
                    };
                    click (*ed);
                    pump (20);
                }
            }
            juce::AudioBuffer<float> view (buf.getArrayOfWritePointers(), 2, n);
            view.clear();
            st.processBlock (view, midi);
            for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, view, ch, 0, n);
            if (blockNo % perFrame == perFrame - 1)
            {
                pump (34);   // lets the stage's 30 Hz timer and the attachments catch up
                auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
                juce::FileOutputStream os (framesDir.getChildFile ("f_" + juce::String (frame++).paddedLeft ('0', 5) + ".jpg"));
                os.setPosition (0); os.truncate();
                jpg.writeImageToStream (img, os);
            }
        }
        writeWav (out, dir.getChildFile ("audio.wav"));
        std::cout << "Promo: " << frame << " frames, peak " << juce::String (db (out.getMagnitude (0, total)), 1) << " dB -> "
                  << dir.getFullPathName() << "\n";
        ed.reset();
        return 0;
    }

    if (argc >= 3 && juce::String (argv[1]) == "--live")
    {
        juce::File dir (argv[2]);
        dir.createDirectory();
        std::unique_ptr<juce::AudioProcessorEditor> ed (st.createEditor());
        juce::AudioBuffer<float> buf (2, block);
        for (int p = 0; p < StationProcessor::numPacks; ++p)
        {
            st.selectPack (p);
            for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
            for (int b = 0; b < 40; ++b)   // ~0.43 s of audio, the UI ticking along with it
            {
                juce::MidiBuffer midi;
                if (b == 0)
                    for (auto n : { 36, 48, 60, 64, 67, 70, 72 })
                        midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 127), 0);
                buf.clear();
                st.processBlock (buf, midi);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (12);
            }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (dir.getChildFile ("live_" + StationProcessor::packNames[p].toLowerCase() + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
            juce::MidiBuffer off;
            for (auto n : { 36, 48, 60, 64, 67, 70, 72 })
                off.addEvent (juce::MidiMessage::noteOff (1, n), 0);
            for (int b = 0; b < 200; ++b) { buf.clear(); st.processBlock (buf, b == 0 ? off : juce::MidiBuffer()); }
        }
        std::cout << "Live snapshots -> " << dir.getFullPathName() << "\n";
        ed.reset();
        st.selectPack (0);
    }

    // Phone layouts: each pack editor at iPhone 15 Pro Max / 17 Pro Max landscape sizes (points), with Dynamic Island + home bar insets.
    if (argc >= 3 && juce::String (argv[1]) == "--phone")
    {
        juce::File dir (argv[2]);
        dir.createDirectory();
        juce::AudioDeviceManager devices;   // the app's AUDIO / MIDI DEVICES section in SETUP
        devices.initialiseWithDefaultDevices (0, 2);
        StationProcessor::testDeviceManager = &devices;
        struct Phone { const char* name; int w, h; };
        for (auto phone : { Phone { "15promax", 932, 430 }, Phone { "17promax", 956, 440 } })
        {
            hw::safeAreaOverride() = juce::BorderSize<int> (0, 59, 21, 59); // top, left, bottom, right
            for (int p = 0; p < StationProcessor::numPacks; ++p)
                for (int view = 0; view < 3; ++view)   // STAGE, EASY, MIXER
                {
                    auto& pack = st.getPack (p);
                    auto easy = view == 1, mixer = view == 2;
                    if (auto* k = dynamic_cast<keyspack::WorshipKeysProcessor*> (&pack)) { k->easyView = easy; k->mixerView = mixer; }
                    if (auto* sy = dynamic_cast<synthpack::AnthemSynthProcessor*> (&pack)) { sy->easyView = easy; sy->mixerView = mixer; }
                    if (auto* o = dynamic_cast<orch::OrchestraProcessor*> (&pack)) { o->easyView = easy; o->mixerView = mixer; }
                    std::unique_ptr<juce::AudioProcessorEditor> ed (pack.createEditor());
                    ed->setSize (phone.w, phone.h);
                    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
                    juce::FileOutputStream os (dir.getChildFile (juce::String ("phone_") + phone.name + "_" + StationProcessor::packNames[p].toLowerCase()
                                                                 + (view == 0 ? "_stage" : view == 1 ? "_easy" : "_mixer") + ".png"));
                    os.setPosition (0); os.truncate();
                    juce::PNGImageFormat().writeImageToStream (img, os);
                }
            // The whole Station frame (pack buttons + embedded pack) and the controller setup page.
            {
                for (int p = 0; p < StationProcessor::numPacks; ++p)   // the Station opens each pack on its STAGE
                {
                    auto& pack = st.getPack (p);
                    if (auto* k = dynamic_cast<keyspack::WorshipKeysProcessor*> (&pack)) k->easyView = k->mixerView = false;
                    if (auto* sy = dynamic_cast<synthpack::AnthemSynthProcessor*> (&pack)) sy->easyView = sy->mixerView = false;
                    if (auto* o = dynamic_cast<orch::OrchestraProcessor*> (&pack)) o->easyView = o->mixerView = false;
                }
                std::unique_ptr<juce::AudioProcessorEditor> ed (st.createEditor());
                ed->setSize (phone.w, phone.h);
                auto snap = [&] (const juce::String& name)
                {
                    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
                    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
                    juce::FileOutputStream os (dir.getChildFile (juce::String ("phone_") + phone.name + "_station_" + name + ".png"));
                    os.setPosition (0); os.truncate();
                    juce::PNGImageFormat().writeImageToStream (img, os);
                };
                for (int p = 0; p < StationProcessor::numPacks; ++p)
                {
                    st.selectPack (p);
                    snap (StationProcessor::packNames[p].toLowerCase());
                }
                for (auto* c : ed->getChildren())
                    if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "SETUP")
                        b->triggerClick();
                snap ("setup");
                st.selectPack (0);
            }
            hw::safeAreaOverride() = {};
        }
        StationProcessor::testDeviceManager = nullptr;
        std::cout << "Phone snapshots done\n";
        return 0;
    }

    //==========================================================================
    std::cout << "\nOrchestra presets\n";
    st.selectPack (2);
    auto& presets = orch::getPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        orchestra.setCurrentProgram (i);
        wait (st, 0.1);
        auto r = render (st, praisePhrase(), 8.0);
        auto name = juce::String (presets[(size_t) i].name);
        writeWav (r.audio, root.getChildFile ("renders").getChildFile (juce::String (i + 1).paddedLeft ('0', 2) + "_" + name.replace (" ", "_").replace ("+", "and") + ".wav"));
        float rms = 0;
        for (int ch = 0; ch < 2; ++ch) rms = juce::jmax (rms, r.audio.getRMSLevel (ch, 0, r.audio.getNumSamples()));
        std::cout << "  " << name.paddedRight (' ', 24) << " peak " << juce::String (db (r.audio.getMagnitude (0, r.audio.getNumSamples())), 1)
                  << " dB   rms " << juce::String (db (rms), 1) << " dB   " << (r.finite ? "ok" : "NaN!") << "\n";
        check (r.finite && r.audio.getMagnitude (0, r.audio.getNumSamples()) > 0.05f, name + " renders cleanly");
        wait (st, 3.0);
    }

    // Long held chord: sustains must loop, not fade out when the recordings run out (~8 s).
    for (auto index : { 0 })
    {
        orchestra.setCurrentProgram (index);
        wait (st, 0.1);
        std::vector<Ev> ev;
        chord (ev, 0.0, 18.0, { 45, 62, 66, 69 }, 100);
        auto r = render (st, ev, 20.0);
        auto rmsAt = [&] (double from, double to)
        {
            auto s0 = (int) (from * rate), n = (int) ((to - from) * rate);
            return juce::jmax (r.audio.getRMSLevel (0, s0, n), r.audio.getRMSLevel (1, s0, n));
        };
        auto early = db (rmsAt (2, 5)), late = db (rmsAt (13, 17));
        check (r.finite && late > early - 6.0f, juce::String (presets[(size_t) index].name) + " holds 18 s ("
                                                    + juce::String (early, 1) + " -> " + juce::String (late, 1) + " dB)");
        writeWav (r.audio, root.getChildFile ("renders").getChildFile ("hold_" + juce::String (index + 1) + ".wav"));
        wait (st, 4.0);
    }

    //==========================================================================
    // Reverb pedal types: Classic (the pack's own reverb) / Bloom / Shimmer / Cloud, per pack. Each must stay clean,
    // add a long tail, and stay in level with the dry sound.
    std::cout << "\nReverb pedal types\n";
    {
        auto& synthPack = dynamic_cast<synthpack::AnthemSynthProcessor&> (st.getPack (1));
        struct PackUnderTest { int index; juce::AudioProcessorValueTreeState* apvts; const char* name; };
        for (auto pk : { PackUnderTest { 0, &keys.apvts, "Keys" }, PackUnderTest { 1, &synthPack.apvts, "Synth" },
                         PackUnderTest { 2, &orchestra.apvts, "Orchestra" } })
        {
            auto set = [&] (const char* id, float v) { if (auto* p = pk.apvts->getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
            st.selectPack (pk.index);
            if (pk.index == 0) useShortKeys(); else st.getPack (pk.index).setCurrentProgram (0);
            set ("delayMix", 0.0f);
            if (pk.index == 2) set ("timpani", -60.0f);
            auto phrase = [] { std::vector<Ev> ev; chord (ev, 0.0, 1.5, { 48, 60, 64, 67 }, 100); chord (ev, 2.0, 1.5, { 53, 60, 65, 69 }, 90); return ev; };
            auto rmsOf = [] (const Result& r, double from, double to)
            {
                auto s0 = (int) (from * rate), n = (int) ((to - from) * rate);
                return db (juce::jmax (r.audio.getRMSLevel (0, s0, n), r.audio.getRMSLevel (1, s0, n)));
            };
            set ("revType", 0.0f);
            set ("revMix", 0.0f);
            wait (st, 8.0);
            auto dry = render (st, phrase(), 9.0);
            auto dryBody = rmsOf (dry, 0.0, 3.5), dryTail = rmsOf (dry, 5.5, 8.5);
            writeWav (dry.audio, root.getChildFile ("renders").getChildFile ("reverb_dry_" + juce::String (pk.name).toLowerCase() + ".wav"));
            for (int t = spacefx::SpaceReverb::bloom; t <= spacefx::SpaceReverb::cloud; ++t)
            {
                auto name = juce::String (pk.name) + " " + spacefx::SpaceReverb::typeNames[t];
                set ("revType", (float) t);
                set ("revMix", 0.5f);
                set ("revDecay", 6.0f);
                wait (st, 0.2);
                auto r = render (st, phrase(), 9.0);
                auto peak = r.audio.getMagnitude (0, r.audio.getNumSamples());
                auto body = rmsOf (r, 0.0, 3.5), tail = rmsOf (r, 5.5, 8.5);
                std::cout << "  " << name.paddedRight (' ', 18) << " peak " << juce::String (db (peak), 1) << " dB   played " << juce::String (body, 1)
                          << " (dry " << juce::String (dryBody, 1) << ")   tail " << juce::String (tail, 1) << " (dry " << juce::String (dryTail, 1) << ")\n";
                if (pk.index == 0)
                    writeWav (r.audio, root.getChildFile ("renders").getChildFile ("reverb_" + spacefx::SpaceReverb::typeNames[t].toLowerCase() + ".wav"));
                check (r.finite && peak < 1.2f, name + ": clean, no runaway");
                check (tail > dryTail + 12.0f, name + ": adds a long tail (+" + juce::String (tail - dryTail, 1) + " dB)");
                check (std::abs (body - dryBody) < 6.0f, name + ": level in line with the dry sound");
                set ("revType", 0.0f);
                set ("revMix", 0.0f);
                wait (st, 0.5);
            }
            if (pk.index == 0)
            {
                set ("revType", (float) spacefx::SpaceReverb::shimmer);
                set ("revMix", 1.0f);
                set ("revDecay", 15.0f);
                auto longOne = render (st, phrase(), 30.0);
                check (longOne.finite && rmsOf (longOne, 25, 30) < rmsOf (longOne, 5, 10), "Keys Shimmer at 15 s decay and full mix still dies away");
                set ("revType", 0.0f);
                set ("revMix", 0.0f);
                wait (st, 50.0);   // trails: the 15 s tail rings out on its own first
                auto back = render (st, phrase(), 9.0);
                check (std::abs (rmsOf (back, 5.5, 8.5) - dryTail) < 1.5f, "back to Classic: the ambient tail rings out, then is gone");

                // Switching type while a chord sounds must not step the level (no click / dropout): compare the
                // 40 ms on either side of each switch, Classic -> Bloom -> Shimmer -> Cloud -> Classic. The characters morph over
                // ~60 ms, which moves the level up to ~2 dB; the old hard cut was ~8 dB.
                set ("revMix", 0.5f);
                set ("revDecay", 6.0f);
                wait (st, 1.0);
                float worst = 0;
                juce::String worstAt;
                std::vector<Ev> hold;
                chord (hold, 0.0, 30.0, { 47, 59, 62, 66 }, 96);
                auto before = render (st, hold, 1.5);
                for (int t : { 1, 2, 3, 0 })
                {
                    set ("revType", (float) t);
                    auto after = render (st, {}, 1.5);
                    auto win = (int) (0.04 * rate);   // 40 ms: longer than a low note's cycle, shorter than any fade
                    auto a = db (before.audio.getRMSLevel (0, before.audio.getNumSamples() - win, win));
                    auto b = db (after.audio.getRMSLevel (0, 0, win));
                    if (std::abs (b - a) > worst) { worst = std::abs (b - a); worstAt = spacefx::SpaceReverb::typeNames[t]; }
                    before = std::move (after);
                }
                std::vector<Ev> release;
                for (auto n : { 47, 59, 62, 66 }) release.push_back ({ 0.0, off (n) });
                render (st, release, 0.1);
                check (worst < 2.5f, "switching reverb type while playing never steps the level (worst "
                                         + juce::String (worst, 2) + " dB, into " + worstAt + ")");
                set ("revMix", 0.0f);
                wait (st, 12.0);
            }
            st.getPack (pk.index).setCurrentProgram (0);
        }
        useShortKeys();
        st.selectPack (0);
    }

    //==========================================================================
    std::cout << "\nSwitching + routing\n";
    useShortKeys();
    orchestra.setCurrentProgram (0);
    st.getPack (1).setCurrentProgram (0);

    st.selectPack (0);
    wait (st, 4.0);
    {
        std::vector<Ev> ev;
        chord (ev, 0.0, 0.5, { 60, 64, 67 }, 100);
        auto r = render (st, ev, 1.0);
        check (r.packPeak[0] > 0.01f && r.packPeak[1] < 1e-4f && r.packPeak[2] < 1e-4f, "notes go to the selected pack only (Keys)");
    }

    // MIDI learn on the Synth and Orchestra Easy pages: the same controller knob drives whichever pack is on screen.
    {
        auto& synth = dynamic_cast<synthpack::AnthemSynthProcessor&> (st.getPack (1));
        auto value = [] (juce::AudioProcessor& p, const char* id)
        {
            auto& apvts = dynamic_cast<synthpack::AnthemSynthProcessor*> (&p) != nullptr ? dynamic_cast<synthpack::AnthemSynthProcessor&> (p).apvts
                                                                                          : dynamic_cast<orch::OrchestraProcessor&> (p).apvts;
            return apvts.getRawParameterValue (id)->load();
        };
        st.selectPack (1);
        synth.midiLearn.startLearn ("revMix");
        render (st, { { 0.0, cc (74, 10) } }, 0.05);
        check (synth.midiLearn.getMappedCC ("revMix") == 74 && ! synth.midiLearn.isAnyLearning(), "Synth: reverb knob learned CC 74");
        render (st, { { 0.0, cc (74, 127) } }, 0.05);
        check (std::abs (value (synth, "revMix") - 1.0f) < 1e-3f, "Synth: CC 74 = 127 -> reverb 100%");
        render (st, { { 0.0, cc (74, 0) } }, 0.05);
        check (value (synth, "revMix") < 1e-3f, "Synth: CC 74 = 0 -> reverb 0%");
        render (st, { { 0.0, cc (1, 100) }, { 0.0, cc (64, 127) }, { 0.01, cc (64, 0) }, { 0.02, cc (1, 0) } }, 0.05);
        check (synth.midiLearn.getMappedCC ("revMix") == 74, "Synth: mod wheel + pedal don't disturb the mapping");

        st.selectPack (2);
        orchestra.midiLearn.startLearn ("strings");
        render (st, { { 0.0, cc (74, 5) } }, 0.05);
        check (orchestra.midiLearn.getMappedCC ("strings") == 74, "Orchestra: strings fader learned the same CC 74");
        render (st, { { 0.0, cc (74, 0) } }, 0.05);
        check (value (orchestra, "strings") <= -59.9f, "Orchestra: CC 74 = 0 -> strings OFF");
        render (st, { { 0.0, cc (74, 127) } }, 0.05);
        check (value (orchestra, "strings") > 5.9f && value (synth, "revMix") < 1e-3f, "Orchestra: CC 74 moves only the pack on screen");

        orchestra.midiLearn.startLearn ("revMix");   // relearning a CC takes it from the old fader
        render (st, { { 0.0, cc (74, 64) } }, 0.05);
        check (orchestra.midiLearn.getMappedCC ("revMix") == 74 && orchestra.midiLearn.getMappedCC ("strings") < 0, "Orchestra: one CC -> one fader");

        synth.midiLearn.clearAll();
        orchestra.midiLearn.clearAll();
        orchestra.setCurrentProgram (0);
        synth.setCurrentProgram (0);
        st.selectPack (0);
    }

    // Keys: the octave-down layer adds the C2 string under a played C3 (measured dry, so the compressor can't hide it).
    {
        for (int i = 0; i < keys.getNumPrograms(); ++i)
            if (keys.getProgramName (i) == "Soft Prayer Keys") keys.setCurrentProgram (i);
        auto set = [&] (const char* id, float v) { if (auto* p = keys.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        for (auto id : { "comp", "drive", "chorusMix", "delayMix", "revMix", "shimmer" }) set (id, 0.0f);
        set ("padLevel", -60.0f); // piano only
        set ("hpf", 20.0f);       // the patch's low cut would sit right on the 65 Hz band we measure
        auto bandAt65 = [&]
        {
            wait (st, 4.0);
            auto r = render (st, { { 0.0, on (48, 100) }, { 1.0, off (48) } }, 1.0);
            juce::IIRFilter a, b;   // narrow band around 65 Hz (C2), an octave below C3's 131 Hz fundamental
            a.setCoefficients (juce::IIRCoefficients::makeBandPass (rate, 65.4, 4.0));
            b.setCoefficients (juce::IIRCoefficients::makeBandPass (rate, 65.4, 4.0));
            double e = 0;
            for (int i = 0; i < r.audio.getNumSamples(); ++i) { auto x = b.processSingleSampleRaw (a.processSingleSampleRaw (r.audio.getSample (0, i))); e += x * x; }
            return 10.0 * std::log10 (e + 1e-12);
        };
        set ("pianoLow", 0.0f);
        auto plain = bandAt65();
        set ("pianoLow", 0.5f);
        auto layered = bandAt65();
        check (layered > plain + 6.0, "Keys: Low Octave adds the octave-down string (+" + juce::String (layered - plain, 1) + " dB at 65 Hz)");
        useShortKeys();
    }

    // Out of the box (KeyLab Essential mk3): wheel CC 114 sends 64 then 65 / 63 per click = patches,
    // arrow buttons CC 25 / 26 = packs.
    st.selectPack (0);
    keys.setCurrentProgram (0);
    render (st, { { 0.0, cc (114, 64) }, { 0.0, cc (114, 65) } }, 0.05);
    st.applyPendingPatchChange();
    check (keys.getCurrentProgram() == 1, "Arturia wheel click -> next Keys patch");
    render (st, { { 0.0, cc (114, 64) }, { 0.0, cc (114, 63) }, { 0.1, cc (114, 64) }, { 0.1, cc (114, 63) } }, 0.2);
    st.applyPendingPatchChange();
    check (keys.getCurrentProgram() == keys.getNumPrograms() - 1, "two clicks back wrap to the last patch");
    check (st.getSelectedPack() == 0, "patch wheel doesn't change the pack");
    render (st, { { 0.0, cc (26, 127) }, { 0.1, cc (26, 0) } }, 0.2);
    render (st, { { 0.0, cc (26, 127) }, { 0.1, cc (26, 0) } }, 0.2);
    check (st.getSelectedPack() == 2, "Arturia CC 26 twice -> Orchestra");
    render (st, { { 0.0, cc (25, 127) }, { 0.1, cc (25, 0) } }, 0.2);
    render (st, { { 0.0, cc (25, 127) }, { 0.1, cc (25, 0) } }, 0.2);
    check (st.getSelectedPack() == 0, "Arturia CC 25 twice -> back to Keys");
    useShortKeys();

    // Learning an Arturia wheel: its bare 64 must not make it look like a knob.
    st.startLearn (StationProcessor::patchWheel);
    render (st, { { 0.0, cc (114, 64) }, { 0.0, cc (114, 65) } }, 0.05);
    check (st.getWheelMode() == StationProcessor::relative64, "Arturia wheel learned as endless (64 ignored)");
    st.selectPack (0);

    // Learn the wheel: an Arturia-style endless encoder (65 = one step clockwise).
    st.startLearn (StationProcessor::wheel);
    render (st, { { 0.0, cc (114, 65) } }, 0.05);
    check (st.describeBinding (StationProcessor::wheel) == "CC 114 (ch 1)", "wheel learned: " + st.describeBinding (StationProcessor::wheel));
    check (st.getWheelMode() == StationProcessor::relative64, "wheel detected as endless 64 +/-");
    check (st.getSelectedPack() == 0, "learning doesn't switch");

    render (st, { { 0.0, cc (114, 65) }, { 0.02, cc (114, 65) } }, 0.2);
    check (st.getSelectedPack() == 1, "one detent -> Synth (fast double message debounced)");
    render (st, { { 0.0, cc (114, 66) } }, 0.2);
    check (st.getSelectedPack() == 2, "next detent -> Orchestra");
    render (st, { { 0.0, cc (114, 65) } }, 0.2);
    check (st.getSelectedPack() == 0, "wraps around -> Keys");
    render (st, { { 0.0, cc (114, 63) } }, 0.2);
    check (st.getSelectedPack() == 2, "turning back -> Orchestra");

    // A held note ends on the pack it started on.
    st.selectPack (1);
    wait (st, 4.0);
    {
        auto r = render (st, { { 0.0, on (60, 100) }, { 0.5, cc (114, 65) }, { 1.0, off (60) } }, 8.0);
        check (st.getSelectedPack() == 2, "switched while holding");
        check (r.packPeak[1] > 0.01f && r.packTailPeak[1] < 0.003f,
               "note-off reached the Synth after switching away (tail " + juce::String (db (r.packTailPeak[1]), 1) + " dB)");
        check (r.packPeak[2] < 1e-4f, "the switched-to pack didn't get the old note-off as a sound");
    }

    // Pad buttons: note 36 on ch 10 = next pack, swallowed (never played).
    st.startLearn (StationProcessor::nextPack);
    render (st, { { 0.0, on (36, 90, 10) }, { 0.05, off (36, 10) } }, 0.1);
    check (st.describeBinding (StationProcessor::nextPack) == "Note C1 (ch 10)", "next-pack pad learned: " + st.describeBinding (StationProcessor::nextPack));
    st.selectPack (0);
    wait (st, 4.0);
    {
        auto r = render (st, { { 0.0, on (36, 90, 10) }, { 0.1, off (36, 10) } }, 0.5);
        check (st.getSelectedPack() == 1, "pad press -> next pack");
        check (r.packPeak[0] < 1e-4f && r.packPeak[1] < 1e-4f, "the pad note itself is silent (" + juce::String (db (r.packPeak[0]), 1) + " / " + juce::String (db (r.packPeak[1]), 1) + " dB)");
    }

    // Program change straight to a pack.
    st.startLearn (StationProcessor::selectOrch);
    render (st, { { 0.0, juce::MidiMessage::programChange (1, 2) } }, 0.05);
    st.selectPack (0);
    render (st, { { 0.0, juce::MidiMessage::programChange (1, 2) } }, 0.05);
    check (st.getSelectedPack() == 2, "program change 3 -> Orchestra");

    // Knob / fader as the selector: three zones.
    st.setWheelMode (StationProcessor::absolute);
    render (st, { { 0.0, cc (114, 10) } }, 0.05);
    auto a = st.getSelectedPack();
    render (st, { { 0.0, cc (114, 64) } }, 0.05);
    auto b = st.getSelectedPack();
    render (st, { { 0.0, cc (114, 120) } }, 0.05);
    auto c = st.getSelectedPack();
    check (a == 0 && b == 1 && c == 2, "knob zones -> Keys / Synth / Orchestra");

    // Split: each pack on its own channel (defaults 1 / 2 / 3), all playable at once.
    st.setRouting (StationProcessor::splitInputs);
    st.selectPack (0);
    wait (st, 5.0);
    {
        auto r = render (st, { { 0.0, on (60, 100, 2) }, { 0.5, off (60, 2) } }, 1.0);
        check (r.packPeak[1] > 0.01f && r.packPeak[0] < 1e-4f && r.packPeak[2] < 1e-4f, "split: channel 2 plays only the Synth");
        auto r2 = render (st, { { 0.0, on (48, 110, 1) }, { 0.0, on (62, 110, 3) }, { 0.0, on (66, 110, 3) }, { 0.3, off (48, 1) }, { 0.3, off (62, 3) }, { 0.3, off (66, 3) } }, 1.0);
        check (r2.packPeak[0] > 0.01f && r2.packPeak[2] > 0.01f, "split: Keys (ch 1) + Orchestra (ch 3) together");
    }
    st.setPackChannel (1, 0);
    {
        wait (st, 5.0);
        auto r = render (st, { { 0.0, on (60, 100, 7) }, { 0.5, off (60, 7) } }, 1.0);
        check (r.packPeak[1] > 0.01f && r.packPeak[0] < 1e-4f, "split: Synth on 'any channel' hears ch 7");
    }

    // State round trip keeps the selected pack and the packs' own presets.
    st.setRouting (StationProcessor::switchPacks);
    st.selectPack (2);
    keys.setCurrentProgram (3);
    setKeys ("revType", (float) spacefx::SpaceReverb::cloud);
    juce::MemoryBlock state;
    st.getStateInformation (state);
    StationProcessor st2;
    st2.setStateInformation (state.getData(), (int) state.getSize());
    check (st2.getSelectedPack() == 2 && st2.getPack (0).getCurrentProgram() == 3, "project state restores pack + Keys preset");
    check ((int) dynamic_cast<keyspack::WorshipKeysProcessor&> (st2.getPack (0)).apvts.getRawParameterValue ("revType")->load() == spacefx::SpaceReverb::cloud,
           "project state restores the Keys reverb type");
    useShortKeys();

    //==========================================================================
    // Transpose pads: learned as ch 10 notes 40-47. Press = jump to the pad's transpose, press again = 0,
    // hold 1 s = store the current transpose on that pad.
    std::cout << "\nTranspose pads\n";
    {
        auto padOn = [] (int pad) { return on (40 + pad, 100, 10); };
        auto padOff = [] (int pad) { return off (40 + pad, 10); };
        check (st.getPadSemitones (0) == 0 && st.getPadSemitones (1) == 1 && st.getPadSemitones (4) == 4 && st.getPadSemitones (7) == -3,
               "default pads: 0 / +1 / +2 / +3 / +4 / -1 / -2 / -3");
        st.selectPack (0);
        useShortKeys();
        wait (st, 6.0);
        st.startPadLearn (0, true);
        std::vector<Ev> learnEv;
        for (int i = 0; i < StationProcessor::numPads; ++i)
        {
            learnEv.push_back ({ 0.1 * i, padOn (i) });
            learnEv.push_back ({ 0.1 * i + 0.05, padOff (i) });
        }
        render (st, learnEv, 1.0);
        check (st.getPadLearnTarget() < 0 && st.describePad (0) == "Note E1 (ch 10)" && st.describePad (7) == "Note B1 (ch 10)",
               "LEARN ALL: 8 pads in order (" + st.describePad (0) + " ... " + st.describePad (7) + ")");

        auto r = render (st, { { 0.0, padOn (4) }, { 0.1, padOff (4) } }, 0.5);
        check (st.getTranspose() == 4 && st.getActivePad() == 4, "pad 5 press -> transpose +4 (" + juce::String (st.getTranspose()) + ")");
        check (r.packPeak[0] < 1e-4f, "the pad note itself is silent");
        render (st, { { 0.0, padOn (4) }, { 0.1, padOff (4) } }, 0.3);
        check (st.getTranspose() == 0 && st.getActivePad() < 0, "pad 5 again -> back to the song key");
        render (st, { { 0.0, padOn (6) }, { 0.1, padOff (6) }, { 0.2, padOn (2) }, { 0.3, padOff (2) } }, 0.5);
        check (st.getTranspose() == 2 && st.getActivePad() == 2, "pad 7 then pad 3 -> +2 (one press, no stacking)");

        // Hold to store: transpose -5 with the buttons, hold pad 4 for 1.5 s.
        st.setTranspose (-5);
        render (st, { { 0.0, padOn (3) }, { 1.5, padOff (3) } }, 1.8);
        check (st.getPadSemitones (3) == -5 && st.getTranspose() == -5 && st.takePadSavedEvent() == 3, "hold pad 4 -> stores -5 (no jump on release)");
        st.setTranspose (0);
        render (st, { { 0.0, padOn (3) }, { 0.1, padOff (3) } }, 0.3);
        check (st.getTranspose() == -5, "pad 4 press -> -5");

        // Pitch: A4 dry, transposed +12 must sound A5.
        auto goertzel = [] (const juce::AudioBuffer<float>& b, double freq)
        {
            auto w = juce::MathConstants<double>::twoPi * freq / rate;
            double s1 = 0, s2 = 0, c = 2.0 * std::cos (w);
            for (int i = (int) (0.05 * rate); i < (int) (0.6 * rate); ++i)
            {
                auto s0 = b.getSample (0, i) + c * s1 - s2;
                s2 = s1;
                s1 = s0;
            }
            return std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2);
        };
        useShortKeys();
        setKeys ("revMix", 0.0f);
        st.setTranspose (0);
        wait (st, 1.0);
        auto plain = render (st, { { 0.0, on (69, 100) }, { 0.7, off (69) } }, 0.8);
        st.setPadSemitones (1, 12);
        render (st, { { 0.0, padOn (1) }, { 0.1, padOff (1) } }, 2.0);
        auto up12 = render (st, { { 0.0, on (69, 100) }, { 0.7, off (69) } }, 0.8);
        auto ratio = [&] (const Result& x) { return 20.0 * std::log10 ((goertzel (x.audio, 880.0) + 1e-9) / (goertzel (x.audio, 440.0) + 1e-9)); };
        check (st.getTranspose() == 12 && ratio (up12) > ratio (plain) + 20.0,
               "A4 at +12 sounds A5 (880/440 Hz: " + juce::String (ratio (plain), 1) + " -> " + juce::String (ratio (up12), 1) + " dB)");

        // Changing the transpose while a key is held: its note-off still finds the note (nothing hangs).
        useShortKeys();
        st.setTranspose (0);
        wait (st, 6.0);
        st.setTranspose (0);
        auto held = render (st, { { 0.0, on (60, 100) }, { 0.3, padOn (2) }, { 0.35, padOff (2) }, { 0.6, off (60) } }, 6.0);
        check (st.getTranspose() == 2 && held.packPeak[0] > 0.01f && held.packTailPeak[0] < 0.003f,
               "transpose while holding: the note still ends (tail " + juce::String (db (held.packTailPeak[0]), 1) + " dB)");
        st.setPadSemitones (1, 1);
        st.setTranspose (0);
    }

    // Easy page: 9 sliders, any knob on any slider, named profiles, restore default.
    std::cout << "\nEasy sliders\n";
    {
        auto& lay = keys.easyLayout;
        check (lay.getSlot (0) == "pianoLevel" && lay.getSlot (8) == "master" && lay.isDefault(), "Keys: 9 factory sliders");
        lay.assign (3, "bellTone");
        check (lay.getSlot (3) == "bellTone" && ! lay.isDefault(), "put Bells Tone on slider 4");
        lay.saveProfile ("Sunday");
        lay.assign (8, "revDecay");
        check (lay.isModified(), "changing a slider marks the profile as changed");
        lay.saveProfile ("Big room");
        check (lay.getProfileNames().size() == 2 && lay.getCurrentProfile() == "Big room", "two profiles saved");
        check (lay.loadProfile ("Sunday") && lay.getSlot (8) == "master" && lay.getSlot (3) == "bellTone", "load profile 'Sunday'");
        lay.deleteProfile ("Big room");
        check (lay.getProfileNames().size() == 1, "delete a profile");
        lay.restoreDefaults();
        check (lay.isDefault() && lay.getCurrentProfile().isEmpty(), "restore default");
        lay.deleteProfile ("Sunday");
    }

    // Bells: a soft mallet, not a click. Bells only, dry: the first 2 ms stay well under the body of the note.
    {
        useShortKeys();
        setKeys ("pianoLevel", -60.0f);
        setKeys ("bellLevel", 0.0f);
        setKeys ("revMix", 0.0f);
        wait (st, 2.0);
        auto r = render (st, { { 0.0, on (72, 127) }, { 1.0, off (72) } }, 1.5);
        auto start = 0;
        while (start < r.audio.getNumSamples() && std::abs (r.audio.getSample (0, start)) < 1.0e-5f) ++start;
        auto onset = r.audio.getMagnitude (0, start, (int) (0.002 * rate));
        auto body = r.audio.getMagnitude (0, start + (int) (0.02 * rate), (int) (0.05 * rate));
        // high-frequency share: energy above ~5 kHz (one-pole difference) vs total, over the first 300 ms
        double hi = 0, all = 0; float prev = 0;
        for (int i = start; i < start + (int) (0.3 * rate); ++i) { auto x = r.audio.getSample (0, i); hi += (x - prev) * (x - prev); all += x * x; prev = x; }
        auto brightness = 10.0 * std::log10 (hi / (all + 1e-12) + 1e-12);
        std::cout << "  bell onset " << juce::String (db (onset), 1) << " dB, body " << juce::String (db (body), 1) << " dB, brightness "
                  << juce::String (brightness, 1) << " dB\n";
        check (r.finite && body > 0.01f && onset < body * 0.5f, "bells: soft strike (no click)");
        // A pure sine at the bell's pitch (C6, an octave above the key) scores 20*log10 (2 sin (pi f / sr)) here.
        auto sineRef = 20.0 * std::log10 (2.0 * std::sin (juce::MathConstants<double>::pi * 1046.5 / rate));
        check (brightness - sineRef < 4.0, "bells: warm, close to a pure tone (+" + juce::String (brightness - sineRef, 1) + " dB of overtones)");
        setKeys ("bellLevel", -60.0f);
        useShortKeys();
    }

    // Favorites: FAVORITES ONLY steps through just the favorites of the pack.
    std::cout << "\nFavorites\n";
    {
        for (auto i : { 1, 3 }) st.toggleFavorite (0, i);
        check (st.isFavorite (0, 3) && ! st.isFavorite (0, 2) && st.getFavoritePrograms (0).size() == 2, "2 Keys favorites");
        st.setFavoritesOnly (true);
        keys.setCurrentProgram (0);
        juce::String path;
        for (auto step : { 1, 1, 1, -1 })
        {
            st.requestPatchStep (0, step);
            path << keys.getCurrentProgram() << " ";
        }
        check (path.trim() == "1 3 1 3", "favorites only: steps 1 3, wraps (" + path.trim() + ")");
        keys.setCurrentProgram (2);
        st.requestPatchStep (0, 1);
        auto upFrom2 = keys.getCurrentProgram();
        keys.setCurrentProgram (2);
        st.requestPatchStep (0, -1);
        check (upFrom2 == 3 && keys.getCurrentProgram() == 1, "from a non-favorite: next / previous land on the nearest favorite");
        st.requestPatchStep (2, 1); // Orchestra has no favorites and a single patch: stays put
        check (orchestra.getCurrentProgram() == 0, "a one-patch pack stays on its patch");
        st.setFavoritesOnly (false);
        keys.setCurrentProgram (3);
        st.requestPatchStep (0, 1);
        check (keys.getCurrentProgram() == 4, "favorites only off: every patch again");
        for (auto i : { 1, 3 }) st.toggleFavorite (0, i);
        check (st.getFavoritePrograms (0).isEmpty(), "un-favorite");
        useShortKeys();
    }

    //==========================================================================
    // Several keyboards (standalone app, routed by device): KeyLab -> Keys, a second keyboard -> Synth,
    // a third -> Orchestra. All send on channel 1. (Last block: device inputs replace the host MIDI from here.)
    std::cout << "\nMultiple keyboards\n";
    const juce::String keylab ("KL Essential 61 mk3"), other ("Generic USB Keyboard"), third ("Pad Controller");
    st.useArturiaDefaults();
    st.setRouting (StationProcessor::splitInputs);
    for (int p = 0; p < StationProcessor::numPacks; ++p) st.setPackChannel (p, 0);   // any channel
    st.setPackDevice (0, keylab);
    st.setPackDevice (1, other);
    st.setPackDevice (2, third);
    for (int p = 1; p < StationProcessor::numPacks; ++p) st.getPack (p).setCurrentProgram (0);
    useShortKeys();
    st.selectPack (1);   // Synth on screen
    wait (st, 8.0);      // the Synth's long shimmer tails from the tests above must die away
    auto fromDevice = [&] (const juce::String& dev, std::vector<juce::MidiMessage> msgs, double seconds)
    {
        for (auto& m : msgs) st.injectDeviceMidi (dev, m);
        return render (st, {}, seconds);
    };
    {
        auto r = fromDevice (keylab, { on (60, 100) }, 0.5);
        fromDevice (keylab, { off (60) }, 0.1);
        check (r.packPeak[0] > 0.01f && r.packPeak[1] < 1e-4f && r.packPeak[2] < 1e-4f, "KeyLab plays only Keys (" + juce::String (db (r.packPeak[0]), 1) + " / " + juce::String (db (r.packPeak[1]), 1) + " / " + juce::String (db (r.packPeak[2]), 1) + " dB)");
        wait (st, 5.0);
        r = fromDevice (other, { on (64, 100) }, 0.5);
        fromDevice (other, { off (64) }, 0.1);
        check (r.packPeak[1] > 0.01f && r.packPeak[0] < 1e-4f && r.packPeak[2] < 1e-4f, "second keyboard plays only Synth");
        wait (st, 15.0);   // the pad's long reverb tail
        r = fromDevice (third, { on (62, 110) }, 0.5);
        fromDevice (third, { off (62) }, 0.1);
        check (r.packPeak[2] > 0.01f && r.packPeak[0] < 1e-4f && r.packPeak[1] < 1e-4f, "third keyboard plays only Orchestra (" + juce::String (db (r.packPeak[0]), 1) + " / " + juce::String (db (r.packPeak[1]), 1) + " / " + juce::String (db (r.packPeak[2]), 1) + " dB)");
        wait (st, 5.0);
        r = fromDevice (keylab, { on (48, 100) }, 0.0);
        r = fromDevice (other, { on (67, 100) }, 0.5);
        auto r2 = fromDevice (third, { on (55, 110) }, 0.5);
        fromDevice (keylab, { off (48) }, 0.0);
        fromDevice (other, { off (67) }, 0.0);
        fromDevice (third, { off (55) }, 0.1);
        check (r.packPeak[0] > 0.01f && r.packPeak[1] > 0.01f && r2.packPeak[2] > 0.01f, "all three keyboards play at the same time");
    }
    // The KeyLab wheel changes the patch of the pack the KeyLab plays (Keys), not the one on screen (Synth).
    fromDevice (keylab, { cc (114, 64), cc (114, 65) }, 0.05);
    st.applyPendingPatchChange();
    check (st.getPack (0).getCurrentProgram() == shortKeys + 1 && st.getPack (1).getCurrentProgram() == 0, "KeyLab wheel -> next Keys patch in split mode");
    // Another keyboard's knob on CC 26 / CC 114 is just a knob for its own pack.
    fromDevice (other, { cc (26, 127), cc (26, 0), cc (114, 65) }, 0.05);
    st.applyPendingPatchChange();
    check (st.getSelectedPack() == 1 && st.getPack (1).getCurrentProgram() == 0, "second keyboard's CC 26 / 114 don't switch anything");
    fromDevice (keylab, { cc (26, 127), cc (26, 0) }, 0.05);
    check (st.getSelectedPack() == 2, "KeyLab arrow still switches the pack on screen");

    std::cout << "\n" << (failures == 0 ? "ALL TESTS PASSED" : juce::String (failures) + " FAILURE(S)") << "\n";
    return failures == 0 ? 0 : 2;
}
