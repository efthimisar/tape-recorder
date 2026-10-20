#pragma once
// Γραφικό του Tape Recorder (480x500), ανεξάρτητο από το plugin ώστε να δοκιμάζεται μόνο του.
#include <juce_gui_basics/juce_gui_basics.h>
#include "HobbyStyle.h"
#include "RecorderEngine.h"

class TapeView : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 480, kH = 500;

    struct Status
    {
        RecorderEngine::State state = RecorderEngine::State::Armed;
        bool   tapeFull = false;
        double elapsed = 0.0;       // δευτερόλεπτα που έχουν γραφτεί στο τρέχον take
        float  peakL = 0.0f, peakR = 0.0f;   // γραμμικό 0..1 (από το τελευταίο poll)
    };

    TapeView (RecorderEngine&, std::function<void (const juce::File&)> onFolderChosen);
    ~TapeView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // ενημερώνει την εικόνα. dt = χρόνος από την προηγούμενη κλήση (για το γύρισμα των καρουλιών)
    void applyStatus (const Status&, double dt);

private:
    class PedalButton;
    class FolderButton;

    void timerCallback() override;
    void rebuildCassette (float rL, float rR);
    void paintTopScreen (juce::Graphics&);
    void paintCassette (juce::Graphics&);
    static void packRadii (double progress, float& left, float& right);
    void chooseFolder();

    RecorderEngine& engine;
    std::function<void (const juce::File&)> onFolderChosen;
    juce::Typeface::Ptr typeface;
    std::unique_ptr<juce::FileChooser> chooser;

    Status status;
    float meterL = 0.0f, meterR = 0.0f;      // 0..1 στην κλίμακα της οθόνης
    float hubAngleL = 0.0f, hubAngleR = 0.0f;
    float radiusL = 0.0f, radiusR = 0.0f;    // κβαντισμένα (0.5 px)
    double blinkPhase = 0.0;
    juce::Image cassetteBase, hubSprite;     // προ-ζωγραφισμένα, θολωμένα
    float spriteScale = 2.0f;

    std::unique_ptr<PedalButton> pedal;
    std::unique_ptr<FolderButton> folderBtn;
    friend class PedalButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeView)
};
