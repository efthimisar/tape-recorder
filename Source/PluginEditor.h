#pragma once
#include "PluginProcessor.h"
#include "TapeView.h"

class TapeEditor : public juce::AudioProcessorEditor
{
public:
    explicit TapeEditor (TapeProcessor& p)
        : juce::AudioProcessorEditor (p),
          view (p.getEngine(), [&p] (const juce::File& f) { p.setSaveFolder (f); })
    {
        addAndMakeVisible (view);
        setSize (TapeView::kW, TapeView::kH);
        setResizable (false, false);
    }
    void resized() override { view.setBounds (getLocalBounds()); }

private:
    TapeView view;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeEditor)
};
