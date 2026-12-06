#include "PluginProcessor.h"
#include "PluginEditor.h"

// 32 separate mono input buses (In 1 .. In 32) + 32 separate mono output buses (Out 1 .. Out 32)
static juce::AudioProcessor::BusesProperties make32LineByLineInOutBuses()
{
    juce::AudioProcessor::BusesProperties props;
    for (int i = 0; i < 32; ++i)
    {
        props.addBus(true, "In " + juce::String(i + 1), juce::AudioChannelSet::mono(), true);
    }
    for (int i = 0; i < 32; ++i)
    {
        props.addBus(false, "Out " + juce::String(i + 1), juce::AudioChannelSet::mono(), true);
    }
    return props;
}

AeroSphere32OutAzimuthFXProcessor::AeroSphere32OutAzimuthFXProcessor()
    : AudioProcessor(make32LineByLineInOutBuses()),
      apvts(*this, nullptr, "AZIMUTH_32IN32OUT_FX_STATE", createParameterLayout())
{
    azimuthParam = apvts.getRawParameterValue("azimuth_deg");
    elevationParam = apvts.getRawParameterValue("elevation_deg");
    activeChParam = apvts.getRawParameterValue("active_channels");
    spanParam = apvts.getRawParameterValue("azimuth_span");
    passThruParam = apvts.getRawParameterValue("rotation_passthrough");
}

juce::AudioProcessorValueTreeState::ParameterLayout AeroSphere32OutAzimuthFXProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "azimuth_deg", 1 }, "Azimuth",
        juce::NormalisableRange<float>(-180.0f, 180.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "elevation_deg", 1 }, "Elevation",
        juce::NormalisableRange<float>(-90.0f, 90.0f, 0.5f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID{ "active_channels", 1 }, "Active Outputs",
        2, 32, 32));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{ "azimuth_span", 1 }, "32CH Spread",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.5f), 100.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID{ "rotation_passthrough", 1 }, "Keep Input Rotation",
        true));

    return { params.begin(), params.end() };
}

void AeroSphere32OutAzimuthFXProcessor::prepareToPlay(double sampleRate, int)
{
    fs = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    smoothedAzimuthDeg = (azimuthParam != nullptr) ? azimuthParam->load() : 0.0f;
    const float elev = (elevationParam != nullptr) ? elevationParam->load() : 0.0f;
    smoothedElevNorm = juce::jlimit(-1.0f, 1.0f, elev / 90.0f);
    smoothedSpan = ((spanParam != nullptr) ? spanParam->load() : 100.0f) * 0.01f;
}

bool AeroSphere32OutAzimuthFXProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    int totalIn = 0;
    for (int b = 0; b < layouts.inputBuses.size(); ++b)
    {
        const auto& busSet = layouts.inputBuses.getReference(b);
        if (!busSet.isDisabled())
            totalIn += busSet.size();
    }

    int totalOut = 0;
    for (int b = 0; b < layouts.outputBuses.size(); ++b)
    {
        const auto& busSet = layouts.outputBuses.getReference(b);
        if (!busSet.isDisabled())
            totalOut += busSet.size();
    }

    return (totalIn >= 1 && totalIn <= maxBusChannels) && (totalOut >= 2 && totalOut <= maxBusChannels);
}

void AeroSphere32OutAzimuthFXProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    if (numSamples == 0 || totalOut == 0)
        return;

    const int reqCh = (activeChParam != nullptr) ? static_cast<int>(activeChParam->load()) : 32;
    const int desiredCh = juce::jlimit(2, totalOut, reqCh);
    activeChannels.store(desiredCh);

    const float targetAzimuth = (azimuthParam != nullptr) ? azimuthParam->load() : 0.0f;
    const float targetElev = (elevationParam != nullptr) ? elevationParam->load() : 0.0f;
    const float targetElevNorm = juce::jlimit(-1.0f, 1.0f, targetElev / 90.0f);
    const float targetSpan = ((spanParam != nullptr) ? spanParam->load() : 100.0f) * 0.01f;
    const bool keepRotation = (passThruParam != nullptr) ? (*passThruParam > 0.5f) : true;

    currentAzimuthDeg.store(targetAzimuth);

    const float* srcL = buffer.getReadPointer(0);
    const float* srcR = (totalIn > 1) ? buffer.getReadPointer(1) : srcL;

    std::vector<float> inL(static_cast<size_t>(numSamples), 0.0f);
    std::vector<float> inR(static_cast<size_t>(numSamples), 0.0f);

    for (int i = 0; i < numSamples; ++i)
    {
        inL[static_cast<size_t>(i)] = srcL[i];
        inR[static_cast<size_t>(i)] = srcR[i];
    }

    const float smoothAlpha = static_cast<float>(1.0 - std::exp(-2.0 * M_PI * 35.0 / fs));

    for (int ch = 0; ch < totalOut; ++ch)
    {
        float* outPtr = buffer.getWritePointer(ch);
        if (ch >= desiredCh)
        {
            std::fill_n(outPtr, numSamples, 0.0f);
            continue;
        }

        const float* chInPtr = (keepRotation && ch < totalIn) ? buffer.getReadPointer(ch) : nullptr;

        float azLocal = smoothedAzimuthDeg;
        float elLocal = smoothedElevNorm;
        float spLocal = smoothedSpan;

        const float ringAngleBase = (desiredCh > 1)
            ? (static_cast<float>(ch) / static_cast<float>(desiredCh)) * 2.0f * static_cast<float>(M_PI)
            : 0.0f;

        for (int i = 0; i < numSamples; ++i)
        {
            azLocal += smoothAlpha * (targetAzimuth - azLocal);
            elLocal += smoothAlpha * (targetElevNorm - elLocal);
            spLocal += smoothAlpha * (targetSpan - spLocal);

            const float azRad = azLocal * static_cast<float>(M_PI) / 180.0f;
            const float effAngle = ringAngleBase + azRad * spLocal;

            const float pan01 = 0.5f + 0.5f * std::sin(effAngle);
            const float wL = std::cos(pan01 * 0.5f * static_cast<float>(M_PI));
            const float wR = std::sin(pan01 * 0.5f * static_cast<float>(M_PI));

            const float sL = inL[static_cast<size_t>(i)];
            const float sR = inR[static_cast<size_t>(i)];

            float sampleOut = sL * wL + sR * wR;
            if (chInPtr != nullptr)
                sampleOut = 0.5f * (sampleOut + chInPtr[i]);

            const float elevScale = 1.0f + 0.12f * elLocal;
            outPtr[i] = safeClamp(sampleOut * elevScale);
        }
    }

    smoothedAzimuthDeg = targetAzimuth;
    smoothedElevNorm = targetElevNorm;
    smoothedSpan = targetSpan;
}

juce::AudioProcessorEditor* AeroSphere32OutAzimuthFXProcessor::createEditor()
{
    return new AeroSphere32OutAzimuthFXEditor(*this);
}

void AeroSphere32OutAzimuthFXProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void AeroSphere32OutAzimuthFXProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AeroSphere32OutAzimuthFXProcessor();
}
