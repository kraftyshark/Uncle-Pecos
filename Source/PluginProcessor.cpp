#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace unclepecos;

juce::String UnclePecosAudioProcessor::formatValue (int i, float v)
{
    const auto& s = spec (i);
    switch (s.kind)
    {
        case Kind::Toggle:  return v > 0.5f ? "On" : "Off";
        case Kind::Percent: return juce::String (juce::roundToInt (v * 100.0f)) + "%";
        case Kind::Choice:
        {
            auto choices = juce::StringArray::fromTokens (s.choices, "|", "");
            return choices[juce::jlimit (0, choices.size() - 1, juce::roundToInt (v))];
        }
        case Kind::Db:
        case Kind::Bipolar:
        default:            return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout UnclePecosAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& s = spec (i);
        const juce::ParameterID pid { s.id, 1 };
        if (s.kind == Kind::Toggle)
            layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
        else if (s.kind == Kind::Choice)
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
        else
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, juce::NormalisableRange<float> (s.min, s.max), s.def,
                            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); })));
    }
    return layout;
}

UnclePecosAudioProcessor::UnclePecosAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "UnclePecosState", createLayout())
{
    for (int i = 0; i < NumParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (spec (i).id);
    presets.setCurrentName (factoryPresets().front().name);
}

bool UnclePecosAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in  != juce::AudioChannelSet::mono() && in  != juce::AudioChannelSet::stereo()) return false;
    return in.size() <= out.size();
}

void UnclePecosAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    scratch.setSize (2, juce::jmax (1, samplesPerBlock), false, true, false);
    engine.prepare (sampleRate);
    setLatencySamples (0);
}

void UnclePecosAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch) buffer.clear (ch, 0, n);
    if (numIn == 0 || n == 0) return;

    for (int i = 0; i < NumParams; ++i) values[(size_t) i] = raw[(size_t) i]->load();

    if (scratch.getNumSamples() < n) scratch.setSize (2, n, false, true, true);
    auto* L = scratch.getWritePointer (0);
    auto* R = scratch.getWritePointer (1);
    juce::FloatVectorOperations::copy (L, buffer.getReadPointer (0), n);
    juce::FloatVectorOperations::copy (R, buffer.getReadPointer (numIn > 1 ? 1 : 0), n);

    engine.process (L, R, n, values.data());

    if (numOut >= 2) { buffer.copyFrom (0, 0, L, n); buffer.copyFrom (1, 0, R, n); }
    else { auto* o = buffer.getWritePointer (0); for (int i = 0; i < n; ++i) o[i] = 0.5f * (L[i] + R[i]); }

}

int UnclePecosAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }
int UnclePecosAudioProcessor::getCurrentProgram() { return juce::jmax (0, presets.getCurrentIndex()); }
const juce::String UnclePecosAudioProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (factoryPresets()[(size_t) index].name) : juce::String();
}
void UnclePecosAudioProcessor::setCurrentProgram (int index)
{
    if (juce::isPositiveAndBelow (index, getNumPrograms()))
        presets.load (presets.getNames().indexOf (factoryPresets()[(size_t) index].name));
}

void UnclePecosAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void UnclePecosAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const auto name = tree.getProperty ("presetName").toString();
            apvts.replaceState (tree);
            presets.refresh();
            presets.setCurrentName (name);
        }
}

juce::AudioProcessorEditor* UnclePecosAudioProcessor::createEditor() { return new UnclePecosAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UnclePecosAudioProcessor(); }
