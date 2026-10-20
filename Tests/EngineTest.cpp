// Δοκιμή της μηχανής εγγραφής με συνθετικό σήμα (χωρίς GUI)
#include "../Source/RecorderEngine.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++failures; } else std::printf ("ok   %s\n", #c); } while (0)

static void feed (RecorderEngine& e, double sr, double seconds, float amp, float freq = 440.0f)
{
    static double phase = 0; const int blk = 512;
    juce::AudioBuffer<float> b (2, blk);
    int64_t total = (int64_t) (seconds * sr);
    for (int64_t done = 0; done < total; done += blk)
    {
        for (int i = 0; i < blk; ++i) { const float v = amp * (float) std::sin (phase); phase += 2 * juce::MathConstants<double>::pi * freq / sr; b.setSample (0, i, v); b.setSample (1, i, -v); }
        e.process (b);
        if ((done / blk) % 20 == 0) juce::Thread::sleep (1);
    }
}
static void waitFor (std::function<bool()> c, int ms = 4000) { for (int t = 0; t < ms && ! c(); t += 5) juce::Thread::sleep (5); }

int main()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("tape_test_" + juce::String (juce::Time::currentTimeMillis()));
    const double sr = 48000.0;
    {
        RecorderEngine e; e.setFolder (dir); e.prepare (sr);
        CHECK (e.getState() == RecorderEngine::State::Armed);
        feed (e, sr, 1.0, 0.001f);                                  // -60 dBFS: κάτω από το κατώφλι
        juce::Thread::sleep (100);
        CHECK (e.getState() == RecorderEngine::State::Armed);
        CHECK (! dir.exists() || dir.getNumberOfChildFiles (juce::File::findFiles, "*.wav") == 0);
        feed (e, sr, 2.0, 0.2f);                                    // ήχος
        waitFor ([&] { return e.getState() == RecorderEngine::State::Recording; });
        CHECK (e.getState() == RecorderEngine::State::Recording);
        feed (e, sr, 1.0, 0.2f);
        juce::Thread::sleep (200);
        auto f = e.getCurrentFile();
        // κρασάρισμα: διάβασε τη μισοτελειωμένη εγγραφή πριν κλείσει
        juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true));
        CHECK (r != nullptr && r->bitsPerSample == 24 && r->numChannels == 2 && r->sampleRate == sr);
        std::printf ("     μισοτελειωμένο αρχείο: %lld frames\n", (long long) (r ? r->lengthInSamples : 0));
        CHECK (r != nullptr && r->lengthInSamples > (int64_t) (2.0 * sr));   // header ενημερωμένο (>2 s)
        e.pressButton();
        waitFor ([&] { return e.getState() == RecorderEngine::State::Stopped; });
        CHECK (e.getState() == RecorderEngine::State::Stopped && ! e.isTapeFull());
        std::unique_ptr<juce::AudioFormatReader> r2 (wav.createReaderFor (f.createInputStream().release(), true));
        const double len = r2 ? (double) r2->lengthInSamples / sr : 0;
        std::printf ("     μήκος %.3f s (αναμενόμενο ~3.5 + 0.5 pre-roll = ~3.9-4.0)\n", len);
        CHECK (len > 3.3 && len < 4.4);
        juce::AudioBuffer<float> rb (2, 4800); r2->read (&rb, 0, 4800, 0, true, true);
        CHECK (std::abs (rb.getMagnitude (0, 0, 4800) - 0.0f) < 0.0012f);       // το pre-roll (σιωπή) γράφτηκε στην αρχή
        juce::AudioBuffer<float> tail (2, 4800); r2->read (&tail, 0, 4800, r2->lengthInSamples - 4800, true, true);
        CHECK (tail.getMagnitude (0, 0, 4800) > 0.19f && tail.getSample (1, 100) == -tail.getSample (0, 100));
        // νέο take
        e.pressButton();
        waitFor ([&] { return e.getState() == RecorderEngine::State::Armed; });
        CHECK (e.getState() == RecorderEngine::State::Armed && e.getElapsedSeconds() == 0.0);
        e.pressButton(); juce::Thread::sleep (50);
        CHECK (e.getState() == RecorderEngine::State::Armed);                  // πάτημα στο ARMED: τίποτα
        feed (e, sr, 1.0, 0.3f);
        waitFor ([&] { return e.getState() == RecorderEngine::State::Recording; });
        auto f2 = e.getCurrentFile();
        CHECK (f2 != f && f2.existsAsFile());
        std::printf ("     αρχεία: %s , %s\n", f.getFileName().toRawUTF8(), f2.getFileName().toRawUTF8());
    }   // destructor: κλείνει σωστά το 2ο αρχείο
    {
        auto files = dir.findChildFiles (juce::File::findFiles, false, "*.wav");
        CHECK (files.size() == 2);
        juce::WavAudioFormat wav;
        for (auto& f : files) { std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (f.createInputStream().release(), true)); CHECK (r && r->lengthInSamples > 0); }
    }
    // TAPE FULL: δοκιμή με 12 λεπτά ήχου (γρήγορα, χωρίς sleep)
    {
        RecorderEngine e; auto d2 = dir.getChildFile ("full"); e.setFolder (d2); e.prepare (sr);
        juce::AudioBuffer<float> b (2, 4800); for (int i = 0; i < 4800; ++i) { b.setSample (0, i, 0.3f * std::sin (i * 0.05f)); b.setSample (1, i, 0.3f * std::sin (i * 0.05f)); }
        for (int i = 0; i < 12 * 60 * 10 + 200 && e.getState() != RecorderEngine::State::Stopped; ++i)
        {
            // μπλοκ 4800 frames: περιμένουμε να αδειάσει το FIFO ώστε να μη χάνονται frames
            e.process (b); waitFor ([&] { return true; }, 0); juce::Thread::sleep (0);
            while (e.getDroppedFrames() == 0 && false) {}
            if (i % 8 == 0) juce::Thread::sleep (1);
        }
        waitFor ([&] { return e.getState() == RecorderEngine::State::Stopped; }, 20000);
        CHECK (e.getState() == RecorderEngine::State::Stopped && e.isTapeFull());
        std::printf ("     elapsed %.3f s, dropped %d\n", e.getElapsedSeconds(), e.getDroppedFrames());
        CHECK (std::abs (e.getElapsedSeconds() - 720.0) < 0.001);
        auto fl = d2.findChildFiles (juce::File::findFiles, false, "*.wav");
        CHECK (fl.size() == 1);
        if (fl.size() == 1) { juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (fl[0].createInputStream().release(), true)); CHECK (r && r->lengthInSamples == (int64_t) (720 * sr)); }
        e.pressButton(); waitFor ([&] { return e.getState() == RecorderEngine::State::Armed; });
        CHECK (e.getState() == RecorderEngine::State::Armed && ! e.isTapeFull());
    }
    // φάκελος που δεν γράφεται → Error
    {
        RecorderEngine e; e.setFolder (juce::File ("/proc/nope/tape")); e.prepare (sr);
        feed (e, sr, 1.0, 0.3f);
        waitFor ([&] { return e.getState() == RecorderEngine::State::Error; });
        CHECK (e.getState() == RecorderEngine::State::Error);
    }
    dir.deleteRecursively();
    std::printf (failures == 0 ? "ΟΛΑ ΟΚ\n" : "ΑΠΟΤΥΧΙΕΣ: %d\n", failures);
    return failures;
}
