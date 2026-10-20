// Ζωγραφίζει το TapeView χωρίς οθόνη και αποθηκεύει PNG για σύγκριση με το mockup
#include "../Source/TapeView.h"
#include <juce_events/juce_events.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    RecorderEngine engine;
    TapeView view (engine, nullptr);
    using S = RecorderEngine::State;
    struct Case { const char* name; S state; double elapsed; bool full; float pl, pr; };
    const Case cases[] = { { "armed", S::Armed, 0, false, 0.004f, 0.003f }, { "rec3", S::Recording, 180, false, 0.2f, 0.17f },
                           { "rec9", S::Recording, 540, false, 0.25f, 0.2f }, { "full", S::Stopped, 720, true, 0.0f, 0.0f } };
    const juce::File out (argc > 1 ? argv[1] : "/tmp");
    for (auto& c : cases)
    {
        TapeView::Status s; s.state = c.state; s.elapsed = c.elapsed; s.tapeFull = c.full; s.peakL = c.pl; s.peakR = c.pr;
        for (int i = 0; i < 40; ++i) view.applyStatus (s, 1.0 / 30.0);
        auto img = view.createComponentSnapshot (view.getLocalBounds(), true, 2.0f);
        juce::PNGImageFormat png;
        juce::FileOutputStream fos (out.getChildFile (juce::String ("snap_") + c.name + ".png"));
        fos.setPosition (0); fos.truncate();
        png.writeImageToStream (img, fos);
        std::printf ("wrote %s\n", c.name);
    }
}
