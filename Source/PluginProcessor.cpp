#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::PropertiesFile::Options TapeProcessor::settingsOptions()
{
    juce::PropertiesFile::Options o;
    o.applicationName = "TapeRecorder";
    o.folderName = "HobbyAudio";
    o.osxLibrarySubFolder = "Application Support";
    o.filenameSuffix = ".settings";
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    return o;
}

juce::File TapeProcessor::defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Tape");
}

TapeProcessor::TapeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    juce::PropertiesFile props (settingsOptions());
    const juce::File saved (props.getValue ("folder"));
    engine.setFolder (saved != juce::File() ? saved : defaultFolder());
}

TapeProcessor::~TapeProcessor() {}

void TapeProcessor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); }
void TapeProcessor::releaseResources() { engine.release(); }

bool TapeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TapeProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    engine.process (buffer);          // ο ήχος περνά αναλλοίωτος
}

void TapeProcessor::rememberFolder (const juce::File& f)
{
    juce::PropertiesFile props (settingsOptions());
    props.setValue ("folder", f.getFullPathName());
    props.saveIfNeeded();
}

void TapeProcessor::setSaveFolder (const juce::File& f)
{
    engine.setFolder (f);
    rememberFolder (f);
}

void TapeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement xml ("TapeRecorder");
    xml.setAttribute ("folder", engine.getFolder().getFullPathName());
    copyXmlToBinary (xml, dest);
}

void TapeProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName ("TapeRecorder"))
        {
            const juce::File f (xml->getStringAttribute ("folder"));
            if (f != juce::File()) engine.setFolder (f);
        }
}

juce::AudioProcessorEditor* TapeProcessor::createEditor() { return new TapeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TapeProcessor(); }
