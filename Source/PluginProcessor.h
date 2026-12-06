#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>
#include <cmath>
#include <atomic>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

class AeroSphere32OutAzimuthFXProcessor : public juce::AudioProcessor
{
public:
    AeroSphere32OutAzimuthFXProcessor();
    ~AeroSphere32OutAzimuthFXProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
   #endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    float getCurrentAzimuthDeg() const noexcept { return currentAzimuthDeg.load(); }
    int getActiveChannelsCount() const noexcept { return activeChannels.load(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static constexpr int maxBusChannels = 32;

    static BusesProperties make32LineByLineInOutBuses();
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static float safeClamp(float x) noexcept { return juce::jlimit(-1.0f, 1.0f, x); }

    std::atomic<float>* azimuthParam = nullptr;
    std::atomic<float>* elevationParam = nullptr;
    std::atomic<float>* activeChParam = nullptr;
    std::atomic<float>* spanParam = nullptr;
    std::atomic<float>* passThruParam = nullptr;

    std::atomic<float> currentAzimuthDeg { 0.0f };
    std::atomic<int> activeChannels { 32 };

    double fs = 48000.0;
    float smoothedAzimuthDeg = 0.0f;
    float smoothedElevNorm = 0.0f;
    float smoothedSpan = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AeroSphere32OutAzimuthFXProcessor)
};
