#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "RecorderEngine.h"

class TapeProcessor : public juce::AudioProcessor
{
public:
    TapeProcessor();
    ~TapeProcessor() override;

    const juce::String getName() const override { return "Tape Recorder"; }
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    RecorderEngine& getEngine() { return engine; }
    void setSaveFolder (const juce::File&);       // ορίζει φάκελο και τον θυμάται για τις επόμενες φορές

private:
    static juce::PropertiesFile::Options settingsOptions();
    static juce::File defaultFolder();
    void rememberFolder (const juce::File&);

    RecorderEngine engine;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapeProcessor)
};
