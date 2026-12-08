#pragma once

/*
    EchoMatrix custom editor.

    This file is included by the generated FaustPluginProcessor.cpp after the
    FaustPlugInAudioProcessor class has been declared. It deliberately keeps
    the DSP and host-parameter layer untouched and only replaces the editor.

    Design notes: docs/3d-gui-concept.md
*/

#include "JuceLibraryCode/JuceHeader.h"
#include "EchoMatrixSync.h"
#include "EchoMatrixFactoryPresets.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <utility>
#include <vector>

namespace EchoMatrixIds
{
    inline juce::String delay (int unit, const juce::String& group, const juce::String& prefix)
    {
        return juce::String ("/EchoMatrix/Delays/") + group + "/" + prefix + "_U" + juce::String (unit);
    }

    inline juce::String matrix (int source, int destination)
    {
        return juce::String ("/EchoMatrix/MatrixMixer/Unit_") + juce::String (source)
             + "_Out/U" + juce::String (source) + "_to_U" + juce::String (destination);
    }

    inline juce::String outputGain()
    {
        return "/EchoMatrix/Delays/Output_Gain";
    }

    inline juce::String effectMix()
    {
        return "/EchoMatrix/Delays/Effect_Mix";
    }

    inline juce::String displayUnit (int unit)
    {
        if (unit == 6) return "L";
        if (unit == 7) return "R";
        return "U" + juce::String (unit);
    }

    inline juce::String delayTime (int unit)
    {
        return delay (unit, "Delay_Time", "DT");
    }

    inline juce::String modFreq (int unit)
    {
        return delay (unit, "ModFreq", "MF");
    }

    inline juce::String modDepth (int unit)
    {
        return delay (unit, "ModDepth", "MD");
    }

    inline juce::String modWave (int unit)
    {
        return delay (unit, "ModWave", "MW");
    }
}

//==============================================================================
/** Preset categories shared by the factory catalog, user files, and the UI. */
namespace EchoMatrixPresets
{
    enum class Category { delay = 0, chorus, rhythmic, specialFx, allSix, uncategorised };

    inline const char* name (Category category)
    {
        switch (category)
        {
            case Category::delay:         return "Delay";
            case Category::chorus:        return "Chorus";
            case Category::rhythmic:      return "Rhythmic";
            case Category::specialFx:     return "SpecialFX";
            case Category::allSix:        return "All Six";
            case Category::uncategorised: return "Uncategorised";
        }

        return "Uncategorised";
    }

    inline juce::String displayName (Category category)
    {
        return juce::String (name (category));
    }

    inline int sortOrder (Category category)
    {
        switch (category)
        {
            case Category::delay:         return 0;
            case Category::chorus:        return 1;
            case Category::rhythmic:      return 2;
            case Category::specialFx:     return 3;
            case Category::allSix:        return 4;
            case Category::uncategorised: return 5;
        }

        return 5;
    }

    inline Category fromString (juce::String text)
    {
        text = text.trim();

        if (text.equalsIgnoreCase ("Delay"))          return Category::delay;
        if (text.equalsIgnoreCase ("Chorus"))         return Category::chorus;
        if (text.equalsIgnoreCase ("Rhythmic"))       return Category::rhythmic;
        if (text.equalsIgnoreCase ("SpecialFX"))      return Category::specialFx;
        if (text.equalsIgnoreCase ("Special FX"))     return Category::specialFx;
        if (text.equalsIgnoreCase ("Special Effects")) return Category::specialFx;
        if (text.equalsIgnoreCase ("All Six"))        return Category::allSix;
        if (text.equalsIgnoreCase ("AllSix"))         return Category::allSix;
        if (text.equalsIgnoreCase ("Uncategorised"))  return Category::uncategorised;
        if (text.equalsIgnoreCase ("Uncategorized"))  return Category::uncategorised;

        return Category::uncategorised;
    }

    inline bool isFactoryCategory (Category category)
    {
        return category != Category::uncategorised;
    }

    inline juce::String folderName (Category category)
    {
        return displayName (category);
    }
}

//==============================================================================
/** Shared patch-level helpers: parameter maps, matrix validation, random values. */
namespace EchoMatrixPatch
{
    using ParamMap = std::map<juce::String, float>;
    using Matrix = std::array<std::array<float, 8>, 8>;

    inline float valueOf (const ParamMap& values, const juce::String& id, float fallback)
    {
        const auto it = values.find (id);
        return it != values.end() ? it->second : fallback;
    }

    inline bool isMatrixId (const juce::String& id)
    {
        return id.startsWith ("/EchoMatrix/MatrixMixer/");
    }

    inline void setDelay (ParamMap& values, int unit, float delayMs,
                          float freq, float depth, float wave)
    {
        values[EchoMatrixIds::delayTime (unit)] = delayMs;
        values[EchoMatrixIds::modFreq (unit)] = freq;
        values[EchoMatrixIds::modDepth (unit)] = depth;
        values[EchoMatrixIds::modWave (unit)] = wave;
    }

    inline void setGain (ParamMap& values, int source, int destination, float gain)
    {
        values[EchoMatrixIds::matrix (source, destination)] = gain;
    }

    /** The Init patch: two delay lines with feedback and dry paths. */
    inline ParamMap basicStereoDelay()
    {
        ParamMap values;

        setDelay (values, 0, 250.0f, 0.05f, 0.0f, 0.5f);
        setDelay (values, 1, 300.0f, 0.05f, 0.0f, 0.5f);

        setGain (values, 0, 0, 0.35f);
        setGain (values, 0, 6, 0.55f);
        setGain (values, 1, 1, 0.30f);
        setGain (values, 1, 7, 0.55f);
        setGain (values, 6, 0, 0.65f);
        setGain (values, 6, 6, 0.45f);
        setGain (values, 7, 1, 0.70f);
        setGain (values, 7, 7, 0.45f);

        values[EchoMatrixIds::outputGain()] = 0.95f;
        values[EchoMatrixIds::effectMix()] = 1.0f;
        return values;
    }

    inline Matrix readMatrix (const ParamMap& values)
    {
        Matrix m {};

        for (int s = 0; s < 8; ++s)
            for (int d = 0; d < 8; ++d)
                m[(size_t) s][(size_t) d] = valueOf (values, EchoMatrixIds::matrix (s, d), 0.0f);

        return m;
    }

    inline void writeMatrix (ParamMap& values, const Matrix& m)
    {
        for (int s = 0; s < 8; ++s)
            for (int d = 0; d < 8; ++d)
                setGain (values, s, d, m[(size_t) s][(size_t) d]);
    }

    /**
        Keeps the patch stable and at a sensible level.

        The feedback loop is the 6 x 6 delay-output -> delay-input submatrix.
        Because all gains are non-negative, the row sum is an upper bound on
        the loop's spectral radius, so a 0.85 row cap guarantees stability with
        margin for fractional-delay interpolation.
    */
    inline void normaliseMatrix (Matrix& m)
    {
        for (int d = 0; d < 6; ++d)
        {
            float sum = 0.0f;
            for (int s = 0; s < 6; ++s)
                sum += m[(size_t) s][(size_t) d];

            if (sum > 0.85f)
            {
                const float scale = 0.85f / sum;
                for (int s = 0; s < 6; ++s)
                    m[(size_t) s][(size_t) d] *= scale;
            }
        }

        for (int d = 0; d < 8; ++d)
        {
            float sum = 0.0f;
            for (int s = 0; s < 8; ++s)
                sum += m[(size_t) s][(size_t) d];

            if (sum > 1.0f)
            {
                const float scale = 1.0f / sum;
                for (int s = 0; s < 8; ++s)
                    m[(size_t) s][(size_t) d] *= scale;
            }
        }

        for (int s = 0; s < 8; ++s)
            for (int d = 0; d < 8; ++d)
                if (m[(size_t) s][(size_t) d] < 0.0005f)
                    m[(size_t) s][(size_t) d] = 0.0f;
    }

    inline bool isAudible (const Matrix& m)
    {
        std::array<bool, 8> fromInput {};
        std::array<bool, 8> toOutput {};
        fromInput[6] = fromInput[7] = true;
        toOutput[6] = toOutput[7] = true;

        for (int pass = 0; pass < 8; ++pass)
        {
            for (int s = 0; s < 8; ++s)
            {
                for (int d = 0; d < 8; ++d)
                {
                    if (m[(size_t) s][(size_t) d] <= 0.0005f)
                        continue;

                    if (fromInput[(size_t) s])
                        fromInput[(size_t) d] = true;

                    if (toOutput[(size_t) d])
                        toOutput[(size_t) s] = true;
                }
            }
        }

        for (int d = 0; d < 6; ++d)
            if (fromInput[(size_t) d] && toOutput[(size_t) d])
                return true;

        return false;
    }

    inline void ensureAudible (Matrix& m, int preferredUnit)
    {
        if (isAudible (m))
            return;

        const int unit = juce::jlimit (0, 5, preferredUnit);
        m[6][(size_t) unit] = juce::jmax (m[6][(size_t) unit], 0.8f);
        m[(size_t) unit][6] = juce::jmax (m[(size_t) unit][6], 0.65f);
        normaliseMatrix (m);
    }

    inline float randomRange (juce::Random& rng, float low, float high)
    {
        return low + (high - low) * rng.nextFloat();
    }

    inline float musicalDivisionMs (juce::Random& rng, double bpm, int choice)
    {
        static const double divisions[] = { 0.25, 1.0 / 3.0, 0.5,
                                            2.0 / 3.0, 1.0, 1.5, 2.0 };
        const double beatMs = 60000.0 / juce::jmax (40.0, bpm);
        const int index = juce::jlimit (0, 6, choice >= 0 ? choice : rng.nextInt (7));
        return (float) juce::jlimit (20.0, 2000.0, beatMs * divisions[index]);
    }

    inline float randomModFreq (juce::Random& rng, bool shortDelay)
    {
        return shortDelay ? randomRange (rng, 0.10f, 1.80f)
                          : randomRange (rng, 0.05f, 0.55f);
    }

    inline float randomModDepth (juce::Random& rng, bool shortDelay, float intensity)
    {
        const float base = shortDelay ? randomRange (rng, 0.06f, 0.30f)
                                      : randomRange (rng, 0.005f, 0.10f);
        return juce::jlimit (0.0f, 0.8f, base * juce::jmax (0.0f, intensity));
    }
}

//==============================================================================
/** One parsed <EchoMatrixPreset> document, shared by factory and user presets. */
namespace EchoMatrixPresets
{
    struct ParsedPreset
    {
        juce::String name;
        Category category = Category::uncategorised;
        int version = 1;
        juce::String seed;
        EchoMatrixPatch::ParamMap values;
        std::array<EchoMatrixSync::State, 6> sync {};
    };

    inline bool parseElement (const juce::XmlElement& xml, ParsedPreset& parsed)
    {
        if (! xml.hasTagName ("EchoMatrixPreset"))
            return false;

        parsed = {};
        parsed.name = xml.getStringAttribute ("name");
        parsed.version = xml.getIntAttribute ("version", 1);
        parsed.seed = xml.getStringAttribute ("seed");
        parsed.category = fromString (xml.getStringAttribute ("category"));

        for (auto* child = xml.getFirstChildElement(); child != nullptr;
             child = child->getNextElement())
        {
            if (child->hasTagName ("PARAM"))
            {
                const auto id = child->getStringAttribute ("id");
                if (id.isNotEmpty())
                    parsed.values[id] = (float) child->getStringAttribute ("value").getDoubleValue();
            }
            else if (child->hasTagName ("SYNC"))
            {
                const int unit = child->getIntAttribute ("unit", -1);
                if (unit >= 0 && unit < 6)
                {
                    auto& state = parsed.sync[(size_t) unit];
                    state.enabled = child->getBoolAttribute ("enabled", false);
                    state.division = juce::jlimit (0, EchoMatrixSync::numDivisions - 1,
                                                   child->getIntAttribute ("division",
                                                                           EchoMatrixSync::defaultDivision));
                }
            }
        }

        return true;
    }

    inline Category categoryFromFolder (const juce::File& file)
    {
        return fromString (file.getParentDirectory().getFileName());
    }

    inline bool readFileHeader (const juce::File& file, juce::String& name, Category& category)
    {
        juce::XmlDocument document (file);
        if (auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixPreset"))
        {
            name = xml->getStringAttribute ("name");

            if (name.isEmpty())
                name = file.getFileNameWithoutExtension();

            if (xml->hasAttribute ("category"))
                category = fromString (xml->getStringAttribute ("category"));
            else
                category = categoryFromFolder (file);

            return true;
        }

        name = file.getFileNameWithoutExtension();
        category = categoryFromFolder (file);
        return false;
    }
}

//==============================================================================
/** A labelled rotary control bound to one Faust parameter path. */
class EchoMatrixParamKnob : public juce::Component
{
public:
    EchoMatrixParamKnob()
    {
        title.setJustificationType (juce::Justification::centred);
        title.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.88f));
        title.setFont (juce::Font (12.5f, juce::Font::bold));
        addAndMakeVisible (title);

        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 74, 17);
        slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff35d0c0));
        slider.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a3542));
        slider.setColour (juce::Slider::thumbColourId, juce::Colour (0xffe6edf3));
        slider.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        slider.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff111827));
        slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff2a3542));
        slider.onValueChange = [this]
        {
            if (! updating && callback != nullptr)
                callback (paramId, slider.getValue());
        };
        addAndMakeVisible (slider);
    }

    void setup (const juce::String& titleText,
                const juce::String& id,
                double minValue,
                double maxValue,
                double stepValue,
                const juce::String& suffix,
                double skew,
                std::function<void (const juce::String&, double)> onChange)
    {
        paramId = id;
        callback = std::move (onChange);
        title.setText (titleText, juce::dontSendNotification);

        slider.setRange (minValue, maxValue, stepValue);
        slider.setTextValueSuffix (suffix);
        if (skew > 0.0)
            slider.setSkewFactor (skew);

        slider.setValue (juce::jlimit (minValue, maxValue, slider.getValue()),
                         juce::dontSendNotification);
    }

    void setParamId (const juce::String& id) { paramId = id; }
    void setTitleText (const juce::String& text) { title.setText (text, juce::dontSendNotification); }

    void refresh (double value)
    {
        if (! slider.isMouseButtonDown())
        {
            updating = true;
            slider.setValue (value, juce::dontSendNotification);
            updating = false;
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colour (0xff121a23));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (juce::Colour (0xff263241));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4);
        title.setBounds (r.removeFromTop (18));
        slider.setBounds (r);
    }

private:
    juce::Label title;
    juce::Slider slider;
    juce::String paramId;
    std::function<void (const juce::String&, double)> callback;
    bool updating = false;
};

//==============================================================================
/** Matrix cell that reports right-clicks so the editor can show row/column tools. */
class EchoMatrixMatrixCell : public juce::Slider
{
public:
    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onRightClick != nullptr)
                onRightClick();

            return;
        }

        juce::Slider::mouseDown (e);
    }
};

//==============================================================================
/** The 8 x 8 matrix grid fallback for precise editing. */
class EchoMatrixMatrixGrid : public juce::Component
{
public:
    EchoMatrixMatrixGrid (std::function<float (const juce::String&)> getValueIn,
                          std::function<void (const juce::String&, float)> setValueIn)
        : getValue (std::move (getValueIn)), setValue (std::move (setValueIn))
    {
        setOpaque (true);

        for (int source = 0; source < 8; ++source)
        {
            for (int destination = 0; destination < 8; ++destination)
            {
                auto* s = new EchoMatrixMatrixCell();
                sliders.add (s);
                s->onRightClick = [this, source, destination]
                {
                    if (onCellContextMenu != nullptr)
                        onCellContextMenu (source, destination,
                                           juce::Desktop::getMousePosition());
                };
                s->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
                s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 52, 14);
                s->setRange (0.0, 1.0, 0.001);
                s->setDoubleClickReturnValue (true, 0.0);
                s->setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff35d0c0));
                s->setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff2a3542));
                s->setColour (juce::Slider::thumbColourId, juce::Colour (0xffe6edf3));
                s->setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
                s->setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff111827));
                s->setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff2a3542));
                s->onValueChange = [this, source, destination]
                {
                    setValue (EchoMatrixIds::matrix (source, destination),
                              (float) sliders[source * 8 + destination]->getValue());
                };
                addAndMakeVisible (s);
            }
        }
    }

    std::function<void (int, int, juce::Point<int>)> onCellContextMenu;

    void refresh()
    {
        for (int source = 0; source < 8; ++source)
        {
            for (int destination = 0; destination < 8; ++destination)
            {
                auto* s = sliders[source * 8 + destination];
                if (! s->isMouseButtonDown())
                {
                    const auto value = getValue (EchoMatrixIds::matrix (source, destination));
                    s->setValue (value, juce::dontSendNotification);
                }
            }
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0d1117));

        const auto cell = cellSize();
        const int left = kHeaderLeft;
        const int top = kHeaderTop;

        g.setColour (juce::Colour (0xff1b2430));
        g.fillRect (0, 0, getWidth(), top);
        g.fillRect (0, 0, left, getHeight());

        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (11.0f);

        g.drawText ("To / From", 0, 0, left, top, juce::Justification::centred, false);

        for (int source = 0; source < 8; ++source)
            g.drawText (EchoMatrixIds::displayUnit (source),
                        left + source * cell.first, 0, cell.first, top,
                        juce::Justification::centred, false);

        for (int destination = 0; destination < 8; ++destination)
            g.drawText (EchoMatrixIds::displayUnit (destination),
                        0, top + destination * cell.second, left, cell.second,
                        juce::Justification::centred, false);

        g.setColour (juce::Colours::white.withAlpha (0.08f));
        for (int i = 0; i <= 8; ++i)
        {
            g.drawVerticalLine (left + i * cell.first, (float) top, (float) getHeight());
            g.drawHorizontalLine (top + i * cell.second, (float) left, (float) getWidth());
        }
    }

    void resized() override
    {
        const auto cell = cellSize();

        for (int source = 0; source < 8; ++source)
        {
            for (int destination = 0; destination < 8; ++destination)
            {
                auto* s = sliders[source * 8 + destination];
                s->setBounds (kHeaderLeft + source * cell.first + 2,
                              kHeaderTop + destination * cell.second + 2,
                              juce::jmax (1, cell.first - 4),
                              juce::jmax (1, cell.second - 4));
            }
        }
    }

private:
    std::pair<int, int> cellSize() const
    {
        const int availableW = juce::jmax (1, getWidth() - kHeaderLeft);
        const int availableH = juce::jmax (1, getHeight() - kHeaderTop);
        return { juce::jmax (1, availableW / 8), juce::jmax (1, availableH / 8) };
    }

    static constexpr int kHeaderLeft = 58;
    static constexpr int kHeaderTop = 30;

    std::function<float (const juce::String&)> getValue;
    std::function<void (const juce::String&, float)> setValue;
    juce::OwnedArray<EchoMatrixMatrixCell> sliders;
};

//==============================================================================
/** Rotatable 2.5D delay cloud. */
class EchoMatrixCloudView : public juce::Component
{
public:
    // The previous default distance was 720; dividing by 1.1 makes the
    // initial/reset cloud view render 10% larger.
    static constexpr float defaultViewDistance = 720.0f / 1.1f;

    enum class NodeState { active, inputOnly, outputOnly, isolated };

    struct Vec3
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;
    };

    struct NodeInfo
    {
        juce::String label;
        Vec3 position;
        bool port = false;
        float delayMs = 0.0f;
        float modFreq = 0.05f;
        float modDepth = 0.0f;
        float modWave = 0.5f;
        float baseRadius = 18.0f;
        NodeState state = NodeState::isolated;
    };

    struct Projected
    {
        float x = 0.0f, y = 0.0f, z = 0.0f, scale = 1.0f;
        bool visible = false;
    };

    struct EdgeGeometry
    {
        bool valid = false;
        bool selfLoop = false;
        Projected a, b;
        juce::Point<float> p0, p1, p2;
        juce::Point<float> centre;
        float ringRadius = 0.0f;
        float depth = 0.0f;
    };

    std::function<float (const juce::String&)> getValue;
    std::function<void (int)> onSelectNode;
    std::function<void (int, int)> onSelectEdge;
    std::function<void (int, int, float)> onEdgeGainChanged;
    std::function<void (int, float)> onNodeDelayChanged;
    std::function<void()> onSelectNone;
    std::function<void (int, juce::Point<int>)> onNodeContextMenu;
    std::function<void (int, int, juce::Point<int>)> onEdgeContextMenu;
    std::function<void (juce::Point<int>)> onBackgroundContextMenu;

    EchoMatrixCloudView()
    {
        setOpaque (true);
        setWantsKeyboardFocus (false);
        initNodes();
        resetView();
    }

    void initNodes()
    {
        constexpr float radius = 170.0f;
        constexpr float poleHeight = 190.0f;

        for (int i = 0; i < 6; ++i)
        {
            const float angle = -juce::MathConstants<float>::halfPi
                              + (float) i * juce::MathConstants<float>::twoPi / 6.0f;
            auto& n = nodes[(size_t) i];
            n.label = "U" + juce::String (i);
            n.position = { radius * std::cos (angle), 0.0f, radius * std::sin (angle) };
            n.port = false;
        }

        nodes[6].label = "L";
        nodes[6].position = { 0.0f, poleHeight, 0.0f };
        nodes[6].port = true;

        nodes[7].label = "R";
        nodes[7].position = { 0.0f, -poleHeight, 0.0f };
        nodes[7].port = true;

        for (auto& n : nodes)
            n.baseRadius = n.port ? 23.0f : 18.0f;
    }

    void refreshModel()
    {
        if (getValue == nullptr)
            return;

        for (int i = 0; i < 6; ++i)
        {
            auto& n = nodes[(size_t) i];
            n.delayMs = getValue (EchoMatrixIds::delay (i, "Delay_Time", "DT"));
            n.modFreq = getValue (EchoMatrixIds::delay (i, "ModFreq", "MF"));
            n.modDepth = getValue (EchoMatrixIds::delay (i, "ModDepth", "MD"));
            n.modWave = getValue (EchoMatrixIds::delay (i, "ModWave", "MW"));

            const float t = juce::jlimit (0.0f, 1.0f,
                std::log1p (juce::jmax (0.0f, n.delayMs) / 20.0f)
                    / std::log1p (2000.0f / 20.0f));
            n.baseRadius = 18.0f + 22.0f * t;
        }

        for (int s = 0; s < 8; ++s)
            for (int d = 0; d < 8; ++d)
                gains[(size_t) s][(size_t) d] = getValue (EchoMatrixIds::matrix (s, d));

        computeStates();
        repaint();
    }

    void tick (double seconds)
    {
        const float k = juce::jlimit (0.0f, 1.0f, (float) seconds * 8.0f);
        bool changed = false;

        auto approach = [k, &changed] (float& value, float target)
        {
            if (std::abs (value - target) > 0.01f)
            {
                value += (target - value) * k;
                changed = true;
            }
            else
            {
                value = target;
            }
        };

        approach (camTarget.x, camTargetGoal.x);
        approach (camTarget.y, camTargetGoal.y);
        approach (camTarget.z, camTargetGoal.z);
        approach (distance, distanceGoal);

        if (changed)
            repaint();
    }

    void setSelection (int node, int source, int destination)
    {
        selectedNode = node;
        selectedSource = source;
        selectedDestination = destination;
        repaint();
    }

    void setShowAllZero (bool shouldShow)
    {
        showAllZero = shouldShow;
        repaint();
    }

    void setHighlightInputs (bool shouldHighlight)
    {
        highlightInputs = shouldHighlight;
        repaint();
    }

    void setHighlightOutputs (bool shouldHighlight)
    {
        highlightOutputs = shouldHighlight;
        repaint();
    }

    void focusNode (int node)
    {
        if (node < 0 || node >= 8)
            return;

        camTargetGoal = nodes[(size_t) node].position;
        distanceGoal = 430.0f;
    }

    void resetView()
    {
        yaw = 0.65f;
        pitch = -0.28f;
        camTargetGoal = {};
        distanceGoal = defaultViewDistance;
        repaint();
    }

    juce::String describeNode (int node) const
    {
        if (node < 0 || node >= 8)
            return {};

        const auto& n = nodes[(size_t) node];
        if (n.port)
            return (node == 6 ? juce::String ("L - Left port") : juce::String ("R - Right port"))
                 + "\n" + stateText (n.state);

        return "Delay U" + juce::String (node)
             + "\n" + juce::String::formatted ("%.1f ms", n.delayMs)
             + "\n" + stateText (n.state);
    }

    juce::String stateTextForNode (int node) const
    {
        return node >= 0 && node < 8 ? stateText (nodes[(size_t) node].state) : juce::String();
    }

    juce::String stateText (NodeState state) const
    {
        switch (state)
        {
            case NodeState::active:     return "Active (input + output)";
            case NodeState::inputOnly:  return "Input only";
            case NodeState::outputOnly: return "Output only";
            case NodeState::isolated:   return "Isolated";
        }
        return {};
    }

    void paint (juce::Graphics& g) override
    {
        juce::ColourGradient background (juce::Colour (0xff111827), 0.0f, 0.0f,
                                         juce::Colour (0xff070b10), (float) getWidth(), (float) getHeight(),
                                         false);
        g.setGradientFill (background);
        g.fillAll();

        drawBackdrop (g);

        struct EdgeDraw { int source, destination; float depth; };
        std::vector<EdgeDraw> edges;
        edges.reserve (64);

        for (int s = 0; s < 8; ++s)
        {
            for (int d = 0; d < 8; ++d)
            {
                if (! isEdgeVisible (s, d))
                    continue;

                EdgeGeometry geometry;
                if (getEdgeGeometry (s, d, geometry))
                    edges.push_back ({ s, d, geometry.depth });
            }
        }

        std::sort (edges.begin(), edges.end(), [] (const EdgeDraw& a, const EdgeDraw& b)
        {
            return a.depth > b.depth;
        });

        for (const auto& edge : edges)
            drawEdge (g, edge.source, edge.destination);

        std::array<int, 8> order {};
        for (int i = 0; i < 8; ++i)
            order[(size_t) i] = i;
        std::sort (order.begin(), order.end(), [this] (int a, int b)
        {
            return project (nodes[(size_t) a].position).z
                 > project (nodes[(size_t) b].position).z;
        });

        for (int index : order)
            drawNode (g, index);

        drawHover (g);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        mousePos = e.position;

        if (e.mods.isPopupMenu())
        {
            const int popupNode = nodeAt (e.position);
            if (popupNode >= 0)
            {
                selectedNode = popupNode;
                selectedSource = selectedDestination = -1;
                if (onSelectNode != nullptr)
                    onSelectNode (popupNode);
                repaint();

                if (onNodeContextMenu != nullptr)
                    onNodeContextMenu (popupNode, e.getScreenPosition());
                return;
            }

            int popupSource = -1, popupDestination = -1;
            if (edgeAt (e.position, popupSource, popupDestination))
            {
                selectedNode = -1;
                selectedSource = popupSource;
                selectedDestination = popupDestination;
                if (onSelectEdge != nullptr)
                    onSelectEdge (popupSource, popupDestination);
                repaint();

                if (onEdgeContextMenu != nullptr)
                    onEdgeContextMenu (popupSource, popupDestination, e.getScreenPosition());
                return;
            }

            if (onBackgroundContextMenu != nullptr)
                onBackgroundContextMenu (e.getScreenPosition());
            return;
        }

        const int node = nodeAt (e.position);
        if (node >= 0)
        {
            selectedNode = node;
            selectedSource = selectedDestination = -1;

            if (node < 6)
            {
                draggingNode = true;
                dragNode = node;
                dragStartDelay = nodes[(size_t) node].delayMs;
                dragStartMouse = e.position;
                setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            }

            if (onSelectNode != nullptr)
                onSelectNode (node);
            repaint();
            return;
        }

        int source = -1, destination = -1;
        if (edgeAt (e.position, source, destination))
        {
            selectedNode = -1;
            selectedSource = source;
            selectedDestination = destination;

            draggingEdge = true;
            dragEdgeSource = source;
            dragEdgeDestination = destination;
            dragStartGain = gains[(size_t) source][(size_t) destination];
            dragStartMouse = e.position;

            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);

            if (onSelectEdge != nullptr)
                onSelectEdge (source, destination);
            repaint();
            return;
        }

        // Keep the current selection while the user orbits. A click without
        // movement on empty space clears it in mouseUp().
        orbiting = true;
        pendingDeselect = true;
        dragStart = e.position;
        lastMouse = e.position;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        mousePos = e.position;

        if (draggingNode)
        {
            const float deltaY = dragStartMouse.y - e.position.y; // up = longer
            const float newTime = juce::jlimit (0.1f, 2000.0f,
                                               dragStartDelay + deltaY * 2.0f);
            nodes[(size_t) dragNode].delayMs = newTime;

            if (onNodeDelayChanged != nullptr)
                onNodeDelayChanged (dragNode, newTime);

            repaint();
            return;
        }

        if (draggingEdge)
        {
            const float deltaY = dragStartMouse.y - e.position.y; // up = positive
            const float newGain = juce::jlimit (0.0f, 1.0f,
                                               dragStartGain + deltaY * 0.006f);
            gains[(size_t) dragEdgeSource][(size_t) dragEdgeDestination] = newGain;

            if (onEdgeGainChanged != nullptr)
                onEdgeGainChanged (dragEdgeSource, dragEdgeDestination, newGain);

            hoverEdge = true;
            hoverSource = dragEdgeSource;
            hoverDestination = dragEdgeDestination;
            repaint();
            return;
        }

        if (orbiting)
        {
            if (e.position.getDistanceFrom (dragStart) > 4.0f)
                pendingDeselect = false;

            const auto delta = e.position - lastMouse;
            yaw += delta.x * 0.007f;
            pitch = juce::jlimit (-1.25f, 1.25f, pitch + delta.y * 0.007f);
            lastMouse = e.position;
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (orbiting && pendingDeselect)
        {
            selectedNode = -1;
            selectedSource = selectedDestination = -1;
            if (onSelectNone != nullptr)
                onSelectNone();
            repaint();
        }

        orbiting = false;
        pendingDeselect = false;
        draggingEdge = false;
        dragEdgeSource = dragEdgeDestination = -1;
        draggingNode = false;
        dragNode = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int node = nodeAt (e.position);
        if (node >= 0)
        {
            selectedNode = node;
            selectedSource = selectedDestination = -1;
            if (onSelectNode != nullptr)
                onSelectNode (node);
            focusNode (node);
            repaint();
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        mousePos = e.position;
        hoverNode = nodeAt (e.position);

        int source = -1, destination = -1;
        hoverEdge = edgeAt (e.position, source, destination);
        hoverSource = hoverEdge ? source : -1;
        hoverDestination = hoverEdge ? destination : -1;

        setMouseCursor (hoverNode >= 0 && hoverNode < 6
                            ? juce::MouseCursor::UpDownResizeCursor
                            : (hoverNode >= 0 || hoverEdge)
                                  ? juce::MouseCursor::PointingHandCursor
                                  : juce::MouseCursor::NormalCursor);
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hoverNode = -1;
        hoverEdge = false;
        hoverSource = hoverDestination = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        distanceGoal = juce::jlimit (300.0f, 1400.0f, distanceGoal - wheel.deltaY * 180.0f);
    }

private:
    Projected project (const Vec3& point) const
    {
        Vec3 p { point.x - camTarget.x, point.y - camTarget.y, point.z - camTarget.z };

        const float cy = std::cos (yaw), sy = std::sin (yaw);
        const float x1 = p.x * cy - p.z * sy;
        const float z1 = p.x * sy + p.z * cy;

        const float cp = std::cos (pitch), sp = std::sin (pitch);
        const float y1 = p.y * cp - z1 * sp;
        const float z2 = p.y * sp + z1 * cp;

        const float z = z2 + distance;
        if (z < 10.0f)
            return {};

        const float scale = (620.0f / z);
        const auto centre = getLocalBounds().toFloat().getCentre();

        Projected result;
        result.x = centre.x + x1 * scale;
        result.y = centre.y - y1 * scale;
        result.z = z;
        result.scale = scale;
        result.visible = true;
        return result;
    }

    float screenRadius (int node, const Projected& p) const
    {
        return juce::jlimit (9.0f, 80.0f, nodes[(size_t) node].baseRadius * p.scale);
    }

    bool isEdgeVisible (int source, int destination) const
    {
        const float gain = gains[(size_t) source][(size_t) destination];
        const bool selected = selectedSource == source && selectedDestination == destination;
        const bool incident = selectedNode == source || selectedNode == destination;

        if (gain <= 0.0005f && ! selected && ! incident && ! showAllZero)
            return false;

        return true;
    }

    bool getEdgeGeometry (int source, int destination, EdgeGeometry& result) const
    {
        if (source < 0 || source >= 8 || destination < 0 || destination >= 8)
            return false;

        if (source == destination)
        {
            const auto node = project (nodes[(size_t) source].position);
            if (! node.visible)
                return false;

            result = {};
            result.valid = true;
            result.selfLoop = true;
            result.centre = { node.x, node.y };
            result.ringRadius = screenRadius (source, node) + 19.0f;
            result.depth = node.z;
            result.a = result.b = node;
            return true;
        }

        const auto a = project (nodes[(size_t) source].position);
        const auto b = project (nodes[(size_t) destination].position);
        if (! a.visible || ! b.visible)
            return false;

        result = {};
        result.valid = true;
        result.a = a;
        result.b = b;
        result.p0 = { a.x, a.y };
        result.p2 = { b.x, b.y };

        auto delta = result.p2 - result.p0;
        const float length = delta.getDistanceFromOrigin();
        if (length < 1.0f)
            return false;

        const juce::Point<float> normal { -delta.y / length, delta.x / length };
        // Both directions get the same positive offset relative to their own
        // source->destination vector. Because the reverse edge's vector is
        // flipped, this puts the two directions on opposite sides of the
        // straight line instead of drawing them on top of each other.
        const float offset = 30.0f;
        const auto mid = (result.p0 + result.p2) * 0.5f;
        result.p1 = mid + normal * offset;
        result.depth = (a.z + b.z) * 0.5f;
        return true;
    }

    juce::Colour stateColour (NodeState state) const
    {
        switch (state)
        {
            case NodeState::active:     return juce::Colour (0xff35d0c0);
            case NodeState::inputOnly:  return juce::Colour (0xff4a90e2);
            case NodeState::outputOnly: return juce::Colour (0xffe0a040);
            case NodeState::isolated:   return juce::Colour (0xff6b7280);
        }
        return juce::Colours::grey;
    }

    juce::Colour portColour() const
    {
        return juce::Colour (0xffb0b8c4);
    }

    juce::Colour edgeColour (int source) const
    {
        return nodes[(size_t) source].port ? portColour()
                                           : stateColour (nodes[(size_t) source].state);
    }

    void computeStates()
    {
        std::array<std::array<bool, 8>, 8> adjacency {};
        for (int s = 0; s < 8; ++s)
            for (int d = 0; d < 8; ++d)
                adjacency[(size_t) s][(size_t) d] = gains[(size_t) s][(size_t) d] > 0.0005f;

        std::array<bool, 8> inputReachable {};
        std::array<bool, 8> outputReachable {};

        auto bfs = [&adjacency] (std::array<bool, 8>& seen, bool reverse)
        {
            std::vector<int> queue;
            queue.reserve (8);

            auto add = [&seen, &queue] (int index)
            {
                if (! seen[(size_t) index])
                {
                    seen[(size_t) index] = true;
                    queue.push_back (index);
                }
            };

            add (6);
            add (7);

            for (size_t head = 0; head < queue.size(); ++head)
            {
                const int current = queue[head];
                for (int other = 0; other < 8; ++other)
                {
                    const bool linked = reverse ? adjacency[(size_t) other][(size_t) current]
                                                : adjacency[(size_t) current][(size_t) other];
                    if (linked)
                        add (other);
                }
            }
        };

        bfs (inputReachable, false);
        bfs (outputReachable, true);

        for (int i = 0; i < 8; ++i)
        {
            const bool in = inputReachable[(size_t) i];
            const bool out = outputReachable[(size_t) i];

            nodes[(size_t) i].state = in && out ? NodeState::active
                                      : in         ? NodeState::inputOnly
                                      : out        ? NodeState::outputOnly
                                                   : NodeState::isolated;
        }
    }

    void drawBackdrop (juce::Graphics& g)
    {
        constexpr float radius = 170.0f;

        juce::Path ring;
        bool started = false;
        for (int i = 0; i <= 72; ++i)
        {
            const float angle = (float) i * juce::MathConstants<float>::twoPi / 72.0f;
            const auto p = project ({ radius * std::cos (angle), 0.0f, radius * std::sin (angle) });
            if (! p.visible)
                continue;

            if (! started)
            {
                ring.startNewSubPath (p.x, p.y);
                started = true;
            }
            else
            {
                ring.lineTo (p.x, p.y);
            }
        }

        g.setColour (juce::Colours::white.withAlpha (0.055f));
        g.strokePath (ring, juce::PathStrokeType (1.0f));

        const auto left = project (nodes[6].position);
        const auto right = project (nodes[7].position);
        if (left.visible && right.visible)
        {
            g.setColour (juce::Colours::white.withAlpha (0.045f));
            g.drawLine (left.x, left.y, right.x, right.y, 1.0f);
        }
    }

    void drawEdge (juce::Graphics& g, int source, int destination)
    {
        EdgeGeometry geometry;
        if (! getEdgeGeometry (source, destination, geometry))
            return;

        const float gain = gains[(size_t) source][(size_t) destination];
        const bool zero = gain <= 0.0005f;
        const bool selected = selectedSource == source && selectedDestination == destination;
        const bool incoming = selectedNode >= 0 && destination == selectedNode;
        const bool outgoing = selectedNode >= 0 && source == selectedNode;
        const bool highlightIn = incoming && highlightInputs;
        const bool highlightOut = outgoing && highlightOutputs;
        const bool incidentHighlight = highlightIn || highlightOut;
        const bool highlighted = selected || incidentHighlight;

        float alpha = zero ? (incoming || outgoing || selected ? 0.58f : 0.20f)
                           : 0.25f + 0.75f * gain;

        if (selected)
            alpha = 1.0f;
        else if (selectedNode >= 0)
        {
            if (incidentHighlight)
                alpha = juce::jmax (alpha, 0.82f);
            else if (! incoming && ! outgoing)
                alpha = showAllZero ? juce::jmax (0.18f, alpha * 0.45f)
                                    : alpha * 0.12f;
        }

        auto colour = selected ? juce::Colour (0xffffd166)
                              : (highlightIn ? juce::Colour (0xff6ee7b7)
                                             : (highlightOut ? juce::Colour (0xffffb86c)
                                                             : edgeColour (source)));
        colour = colour.withAlpha (juce::jlimit (0.0f, 1.0f, alpha));

        // Stroke width and arrowhead size share one gain-derived base so a
        // thicker link always gets a larger arrow.
        float baseWidth = zero ? 1.0f : (1.2f + gain * 8.0f);
        if (selected)
            baseWidth += 1.5f;

        const float perspective = (geometry.a.scale + geometry.b.scale) * 0.5f;
        const float drawScale = juce::jlimit (0.65f, 1.6f, perspective);
        const float width = baseWidth * drawScale;

        // Arrowhead length is proportional to the drawn stroke width, with a
        // scaled floor so thin dashed zero-gain links keep a readable head.
        float arrowSize = juce::jmax (9.0f * drawScale, width * 3.4f);
        if (highlighted)
            arrowSize += 2.5f * drawScale;

        juce::Path path;
        if (geometry.selfLoop)
        {
            path.addEllipse (geometry.centre.x - geometry.ringRadius,
                             geometry.centre.y - geometry.ringRadius,
                             geometry.ringRadius * 2.0f,
                             geometry.ringRadius * 2.0f);
        }
        else
        {
            path.startNewSubPath (geometry.p0);
            path.quadraticTo (geometry.p1, geometry.p2);
        }

        if (zero)
        {
            juce::Path dashed;
            const float dashes[] = { 4.0f, 4.0f };
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, path, dashes, 2);
            g.setColour (colour);
            g.fillPath (dashed);
        }
        else
        {
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (width,
                                                      juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }

        const float arrowAlpha = zero ? juce::jmax (0.45f, colour.getFloatAlpha())
                                      : juce::jlimit (0.70f, 1.0f, colour.getFloatAlpha());
        const auto arrowColour = colour.withAlpha (arrowAlpha);

        // A single, larger arrow at the destination end shows the signal-flow
        // direction. Draw it for every link, including zero-gain dashed links.
        // Self-loops are plain rings: the feedback path needs no arrowhead.
        if (! geometry.selfLoop)
        {
            const auto inPoint = quadraticPoint (geometry.p0, geometry.p1, geometry.p2, 0.86f);
            const auto inTangent = quadraticTangent (geometry.p0, geometry.p1, geometry.p2, 0.86f);
            drawArrow (g, inPoint, inTangent, arrowColour, arrowSize);
        }
    }

    void drawNode (juce::Graphics& g, int index)
    {
        const auto p = project (nodes[(size_t) index].position);
        if (! p.visible)
            return;

        auto& node = nodes[(size_t) index];
        const float radius = screenRadius (index, p);
        const auto colour = node.port ? portColour() : stateColour (node.state);
        const bool selected = selectedNode == index;
        const bool hovered = hoverNode == index;
        const bool edgeEndpoint = selectedSource == index || selectedDestination == index;

        if (selected || edgeEndpoint)
        {
            g.setColour ((edgeEndpoint && ! selected ? juce::Colour (0xffffd166) : colour)
                             .withAlpha (0.18f));
            g.fillEllipse (p.x - radius * 1.8f, p.y - radius * 1.8f,
                           radius * 3.6f, radius * 3.6f);
        }

        if (! node.port && node.modDepth > 0.001f)
        {
            const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            const float phase = (float) std::fmod (now * (double) node.modFreq, 1.0);
            const float pulse = 0.5f + 0.5f * std::sin (phase * juce::MathConstants<float>::twoPi);
            const float halo = radius * (1.0f + 0.35f * node.modDepth * (pulse * 2.0f - 1.0f));
            g.setColour (colour.withAlpha (0.10f + 0.20f * node.modDepth));
            g.drawEllipse (p.x - halo, p.y - halo, halo * 2.0f, halo * 2.0f, 1.5f);
        }

        if (node.port)
        {
            const auto r = juce::Rectangle<float> (p.x - radius, p.y - radius * 0.8f,
                                                   radius * 2.0f, radius * 1.6f);
            g.setColour (colour.withAlpha (0.92f));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (selected ? juce::Colours::white
                                  : (edgeEndpoint ? juce::Colour (0xffffd166)
                                                  : colour.brighter (0.35f)));
            g.drawRoundedRectangle (r, 7.0f, (selected || edgeEndpoint) ? 2.5f : 1.5f);
        }
        else
        {
            g.setColour (colour.withAlpha (0.92f));
            g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
            g.setColour (selected ? juce::Colours::white
                                  : (edgeEndpoint ? juce::Colour (0xffffd166)
                                                  : colour.brighter (0.35f)));
            g.drawEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f,
                           (selected || edgeEndpoint) ? 2.5f : 1.5f);
        }

        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.setFont (juce::Font (node.port ? 13.0f : 12.5f, juce::Font::bold));
        g.drawText (node.label,
                    juce::Rectangle<int> ((int) (p.x - radius), (int) (p.y - 9.0f),
                                          (int) (radius * 2.0f), 18),
                    juce::Justification::centred, false);

        if (selected || hovered)
        {
            g.setColour (juce::Colours::white.withAlpha (0.72f));
            g.setFont (10.0f);
            const juce::String detail = node.port ? juce::String ("port")
                                                  : juce::String::formatted ("%.0f ms", node.delayMs);
            g.drawText (detail,
                        juce::Rectangle<int> ((int) (p.x - radius), (int) (p.y + radius + 2.0f),
                                              (int) (radius * 2.0f), 14),
                        juce::Justification::centred, false);
        }
    }

    void drawHover (juce::Graphics& g)
    {
        juce::String text;
        if (hoverNode >= 0)
            text = describeNode (hoverNode);
        else if (hoverEdge)
            text = EchoMatrixIds::displayUnit (hoverSource)
                 + " to " + EchoMatrixIds::displayUnit (hoverDestination)
                 + "\nGain " + juce::String::formatted ("%.3f",
                      gains[(size_t) hoverSource][(size_t) hoverDestination])
                 + "\nDrag up / down to change";

        if (text.isEmpty())
            return;

        const int width = 210;
        const int height = 62;
        auto r = juce::Rectangle<int> ((int) mousePos.x + 14, (int) mousePos.y + 14, width, height)
                     .constrainedWithin (getLocalBounds());

        g.setColour (juce::Colour (0xee0b1118));
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (juce::Colour (0xff3a4a5e));
        g.drawRoundedRectangle (r.toFloat(), 6.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (12.0f);
        g.drawFittedText (text, r.reduced (7), juce::Justification::centredLeft, 4);
    }

    static juce::Point<float> quadraticPoint (juce::Point<float> p0,
                                              juce::Point<float> p1,
                                              juce::Point<float> p2,
                                              float t)
    {
        const float u = 1.0f - t;
        return p0 * (u * u) + p1 * (2.0f * u * t) + p2 * (t * t);
    }

    static juce::Point<float> quadraticTangent (juce::Point<float> p0,
                                                juce::Point<float> p1,
                                                juce::Point<float> p2,
                                                float t)
    {
        return (p1 - p0) * (2.0f * (1.0f - t)) + (p2 - p1) * (2.0f * t);
    }

    static void drawArrow (juce::Graphics& g,
                           juce::Point<float> point,
                           juce::Point<float> direction,
                           juce::Colour colour,
                           float size)
    {
        const float length = direction.getDistanceFromOrigin();
        if (length < 0.001f)
            return;

        direction /= length;
        const juce::Point<float> normal { -direction.y, direction.x };
        juce::Path arrow;
        arrow.addTriangle (point,
                           point - direction * size + normal * (size * 0.48f),
                           point - direction * size - normal * (size * 0.48f));
        g.setColour (colour);
        g.fillPath (arrow);
    }

    int nodeAt (juce::Point<float> position) const
    {
        int best = -1;
        float bestDistance = 1.0e9f;

        for (int i = 0; i < 8; ++i)
        {
            const auto p = project (nodes[(size_t) i].position);
            if (! p.visible)
                continue;

            const float radius = screenRadius (i, p);
            const float d = position.getDistanceFrom ({ p.x, p.y });
            if (d <= radius + 5.0f && d < bestDistance)
            {
                bestDistance = d;
                best = i;
            }
        }

        return best;
    }

    bool edgeAt (juce::Point<float> position, int& source, int& destination) const
    {
        float bestDistance = 1.0e9f;
        bool found = false;

        for (int s = 0; s < 8; ++s)
        {
            for (int d = 0; d < 8; ++d)
            {
                if (! isEdgeVisible (s, d))
                    continue;

                EdgeGeometry geometry;
                if (! getEdgeGeometry (s, d, geometry))
                    continue;

                float distance = 1.0e9f;
                float tolerance = 6.0f;

                if (geometry.selfLoop)
                {
                    distance = std::abs (position.getDistanceFrom (geometry.centre)
                                         - geometry.ringRadius);
                    tolerance = 8.0f;
                }
                else
                {
                    const float gain = gains[(size_t) s][(size_t) d];
                    tolerance = juce::jmax (5.0f, (1.2f + gain * 8.0f) * 0.5f + 3.0f);

                    juce::Point<float> previous = geometry.p0;
                    for (int step = 1; step <= 24; ++step)
                    {
                        const auto current = quadraticPoint (geometry.p0, geometry.p1,
                                                             geometry.p2,
                                                             (float) step / 24.0f);
                        distance = juce::jmin (distance, pointSegmentDistance (position, previous, current));
                        previous = current;
                    }
                }

                if (distance <= tolerance && distance < bestDistance)
                {
                    bestDistance = distance;
                    source = s;
                    destination = d;
                    found = true;
                }
            }
        }

        return found;
    }

    static float pointSegmentDistance (juce::Point<float> point,
                                       juce::Point<float> a,
                                       juce::Point<float> b)
    {
        const auto ab = b - a;
        const float lengthSquared = ab.x * ab.x + ab.y * ab.y;
        if (lengthSquared < 0.0001f)
            return point.getDistanceFrom (a);

        const auto ap = point - a;
        const float t = juce::jlimit (0.0f, 1.0f, (ap.x * ab.x + ap.y * ab.y) / lengthSquared);
        return point.getDistanceFrom (a + ab * t);
    }

    std::array<NodeInfo, 8> nodes;
    std::array<std::array<float, 8>, 8> gains {};

    float yaw = 0.65f;
    float pitch = -0.28f;
    float distance = defaultViewDistance;
    Vec3 camTarget;
    Vec3 camTargetGoal;
    float distanceGoal = defaultViewDistance;

    int selectedNode = -1;
    int selectedSource = -1;
    int selectedDestination = -1;
    bool showAllZero = true;
    bool highlightInputs = true;
    bool highlightOutputs = true;

    int hoverNode = -1;
    bool hoverEdge = false;
    int hoverSource = -1;
    int hoverDestination = -1;

    bool orbiting = false;
    bool pendingDeselect = false;
    bool draggingEdge = false;
    int dragEdgeSource = -1;
    int dragEdgeDestination = -1;
    float dragStartGain = 0.0f;
    bool draggingNode = false;
    int dragNode = -1;
    float dragStartDelay = 0.0f;
    juce::Point<float> dragStart;
    juce::Point<float> dragStartMouse;
    juce::Point<float> lastMouse;
    juce::Point<float> mousePos;
};

//==============================================================================
/** Dark Save Preset dialog: editable name, category choice, Save or Cancel. */
class EchoMatrixSavePresetDialog : public juce::Component
{
public:
    using Callback = std::function<void (bool saved, const juce::String& name,
                                        EchoMatrixPresets::Category category)>;

    EchoMatrixSavePresetDialog (const juce::String& initialName,
                                EchoMatrixPresets::Category initialCategory,
                                Callback callback)
        : onResult (std::move (callback))
    {
        nameLabel.setText ("Name", juce::dontSendNotification);
        nameLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
        nameLabel.setFont (juce::Font (12.5f, juce::Font::bold));
        addAndMakeVisible (nameLabel);

        nameEditor.setText (initialName, juce::dontSendNotification);
        nameEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff111827));
        nameEditor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
        nameEditor.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff3a4a5e));
        nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff35d0c0));
        nameEditor.setSelectAllWhenFocused (true);
        nameEditor.onTextChange = [this] { updateSaveState(); };
        nameEditor.onReturnKey = [this] { commit(); };
        addAndMakeVisible (nameEditor);

        categoryLabel.setText ("Category", juce::dontSendNotification);
        categoryLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
        categoryLabel.setFont (juce::Font (12.5f, juce::Font::bold));
        addAndMakeVisible (categoryLabel);

        for (int i = 0; i < 5; ++i)
            categoryBox.addItem (EchoMatrixPresets::displayName ((EchoMatrixPresets::Category) i), i + 1);

        categoryBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff111827));
        categoryBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        categoryBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4a5e));
        categoryBox.setColour (juce::ComboBox::arrowColourId, juce::Colours::white.withAlpha (0.7f));
        categoryBox.setSelectedId (juce::jlimit (0, 4, (int) initialCategory) + 1,
                                   juce::dontSendNotification);
        addAndMakeVisible (categoryBox);

        styleButton (saveButton, true);
        styleButton (cancelButton, false);
        saveButton.onClick = [this] { commit(); };
        cancelButton.onClick = [this] { cancel(); };
        addAndMakeVisible (saveButton);
        addAndMakeVisible (cancelButton);

        setSize (380, 148);
        updateSaveState();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0d1117));
    }

    void resized() override
    {
        nameLabel.setBounds (16, 18, 76, 18);
        nameEditor.setBounds (100, 14, getWidth() - 116, 26);
        categoryLabel.setBounds (16, 56, 76, 18);
        categoryBox.setBounds (100, 52, getWidth() - 116, 26);

        cancelButton.setBounds (getWidth() - 16 - 88, getHeight() - 16 - 28, 88, 28);
        saveButton.setBounds (getWidth() - 16 - 88 - 8 - 88, getHeight() - 16 - 28, 88, 28);
    }

    void parentHierarchyChanged() override
    {
        if (isShowing() && ! nameEditor.hasKeyboardFocus (true))
            nameEditor.grabKeyboardFocus();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress (juce::KeyPress::returnKey))
        {
            commit();
            return true;
        }

        if (key == juce::KeyPress (juce::KeyPress::escapeKey))
        {
            cancel();
            return true;
        }

        return false;
    }

private:
    void styleButton (juce::TextButton& button, bool primary)
    {
        button.setColour (juce::TextButton::buttonColourId,
                          primary ? juce::Colour (0xff1b2430) : juce::Colour (0xff111827));
        button.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff35d0c0));
        button.setColour (juce::TextButton::textColourOffId,
                          primary ? juce::Colour (0xff35d0c0)
                                  : juce::Colours::white.withAlpha (0.85f));
        button.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    }

    void updateSaveState()
    {
        saveButton.setEnabled (nameEditor.getText().trim().isNotEmpty());
    }

    void commit()
    {
        const auto name = nameEditor.getText().trim();
        if (name.isEmpty())
        {
            nameEditor.grabKeyboardFocus();
            return;
        }

        const auto category = (EchoMatrixPresets::Category)
            juce::jlimit (0, 4, categoryBox.getSelectedId() - 1);

        auto callback = onResult;
        closeDialog();
        if (callback)
            callback (true, name, category);
    }

    void cancel()
    {
        auto callback = onResult;
        closeDialog();
        if (callback)
            callback (false, {}, EchoMatrixPresets::Category::delay);
    }

    void closeDialog()
    {
        if (auto* dialog = findParentComponentOfClass<juce::DialogWindow>())
            dialog->exitModalState (0);
    }

    Callback onResult;
    juce::Label nameLabel;
    juce::Label categoryLabel;
    juce::TextEditor nameEditor;
    juce::ComboBox categoryBox;
    juce::TextButton saveButton { "Save" };
    juce::TextButton cancelButton { "Cancel" };
};

//==============================================================================
/** Replaces the generated generic Faust editor. */
class EchoMatrixCustomEditor : public juce::AudioProcessorEditor,
                               private juce::Timer
{
public:
    explicit EchoMatrixCustomEditor (FaustPlugInAudioProcessor& processorIn)
        : juce::AudioProcessorEditor (&processorIn),
          processor (processorIn),
          tabs (juce::TabbedButtonBar::TabsAtTop)
    {
        setOpaque (true);
        setWantsKeyboardFocus (true);
        setSize (1180, 760);
        setResizable (true, true);
        setResizeLimits (1000, 680, 1600, 1100);

        presetLabel.setText ("Preset", juce::dontSendNotification);
        presetLabel.setJustificationType (juce::Justification::centredLeft);
        presetLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
        presetLabel.setFont (juce::Font (13.0f, juce::Font::bold));
        addAndMakeVisible (presetLabel);

        categoryLabel.setText ("Category", juce::dontSendNotification);
        categoryLabel.setJustificationType (juce::Justification::centredLeft);
        categoryLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
        categoryLabel.setFont (juce::Font (13.0f, juce::Font::bold));
        addAndMakeVisible (categoryLabel);

        categoryBox.setTextWhenNothingSelected ("All");
        categoryBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b2430));
        categoryBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        categoryBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4a5e));
        categoryBox.addItem ("All", 1);
        categoryBox.addItem ("Delay", 2);
        categoryBox.addItem ("Chorus", 3);
        categoryBox.addItem ("Rhythmic", 4);
        categoryBox.addItem ("SpecialFX", 5);
        categoryBox.addItem ("All Six", 6);
        categoryBox.addItem ("Uncategorised", 7);
        categoryBox.setSelectedId (1, juce::dontSendNotification);
        categoryBox.onChange = [this] { refreshPresetList (-1); };
        addAndMakeVisible (categoryBox);

        presetBox.setTextWhenNothingSelected ("Select preset...");
        presetBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff1b2430));
        presetBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        presetBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4a5e));
        presetBox.onChange = [this]
        {
            if (! updatingPresetList)
                loadSelectedPreset();
        };
        addAndMakeVisible (presetBox);

        // The preset name is shown by the preset combo; the name editor is kept
        // as an invisible holder for the current name so Load/Save/Template
        // flows still have a name to prefill.
        presetNameEditor.onTextChange = [this]
        {
            processor.setPresetName (presetNameEditor.getText().trim());
        };

        styleButton (saveButton);
        styleButton (deleteButton);
        styleButton (initButton);
        styleButton (resetViewButton);

        saveButton.onClick = [this] { savePreset(); };
        deleteButton.onClick = [this] { deletePreset(); };
        initButton.onClick = [this] { loadInit(); };
        resetViewButton.onClick = [this] { if (cloud != nullptr) cloud->resetView(); };
        addAndMakeVisible (saveButton);
        addAndMakeVisible (deleteButton);
        addAndMakeVisible (initButton);
        addAndMakeVisible (resetViewButton);

        showZeroButton.setButtonText ("Show all");
        showZeroButton.setTooltip ("Show all 64 matrix links; zero-gain links stay dashed");
        showZeroButton.setColour (juce::ToggleButton::textColourId, juce::Colours::white.withAlpha (0.82f));
        showZeroButton.setColour (juce::ToggleButton::tickColourId, juce::Colour (0xff35d0c0));
        showZeroButton.setToggleState (true, juce::dontSendNotification);
        showZeroButton.onClick = [this]
        {
            if (cloud != nullptr)
                cloud->setShowAllZero (showZeroButton.getToggleState());
        };
        addAndMakeVisible (showZeroButton);

        statusLabel.setJustificationType (juce::Justification::centredRight);
        statusLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.62f));
        statusLabel.setFont (12.0f);
        addAndMakeVisible (statusLabel);

        tabs.setTabBarDepth (28);
        tabs.setOutline (0);
        tabs.setColour (juce::TabbedComponent::backgroundColourId, juce::Colour (0xff0d1117));
        tabs.getTabbedButtonBar().setColour (juce::TabbedButtonBar::tabTextColourId,
                                             juce::Colours::white.withAlpha (0.8f));
        addAndMakeVisible (tabs);

        cloud = new EchoMatrixCloudView();
        cloud->getValue = [this] (const juce::String& id) { return (float) getParam (id); };
        cloud->onSelectNode = [this] (int node) { selectNode (node); };
        cloud->onSelectEdge = [this] (int source, int destination) { selectEdge (source, destination); };
        cloud->onEdgeGainChanged = [this] (int source, int destination, float value)
        {
            setParam (EchoMatrixIds::matrix (source, destination), value);
        };
        cloud->onNodeDelayChanged = [this] (int node, float value)
        {
            setParam (EchoMatrixIds::delayTime (node), value);
        };
        cloud->onSelectNone = [this] { selectNone(); };
        cloud->onNodeContextMenu = [this] (int node, juce::Point<int> screenPos)
        {
            showNodeMenu (node, screenPos);
        };
        cloud->onEdgeContextMenu = [this] (int source, int destination, juce::Point<int> screenPos)
        {
            showEdgeMenu (source, destination, screenPos);
        };
        cloud->onBackgroundContextMenu = [this] (juce::Point<int> screenPos)
        {
            showBackgroundMenu (screenPos);
        };
        tabs.addTab ("Cloud", juce::Colour (0xff1b2430), cloud, true);

        grid = new EchoMatrixMatrixGrid (
            [this] (const juce::String& id) { return (float) getParam (id); },
            [this] (const juce::String& id, float value) { setParam (id, value); });
        grid->onCellContextMenu = [this] (int source, int destination, juce::Point<int> screenPos)
        {
            showMatrixCellMenu (source, destination, screenPos);
        };
        tabs.addTab ("Matrix", juce::Colour (0xff1b2430), grid, true);

        inspectorTitle.setText ("EchoMatrix", juce::dontSendNotification);
        inspectorTitle.setColour (juce::Label::textColourId, juce::Colours::white);
        inspectorTitle.setFont (juce::Font (18.0f, juce::Font::bold));
        inspectorTitle.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (inspectorTitle);

        inspectorInfo.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.72f));
        inspectorInfo.setFont (12.0f);
        inspectorInfo.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (inspectorInfo);

        highlightLabel.setText ("Highlight", juce::dontSendNotification);
        highlightLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.65f));
        highlightLabel.setFont (12.0f);
        addAndMakeVisible (highlightLabel);

        styleToggle (highlightInputsButton, juce::Colour (0xff6ee7b7));
        highlightInputsButton.setTooltip ("Highlight links feeding the selected node");
        highlightInputsButton.setToggleState (true, juce::dontSendNotification);
        highlightInputsButton.onClick = [this]
        {
            if (cloud != nullptr)
                cloud->setHighlightInputs (highlightInputsButton.getToggleState());
        };
        addAndMakeVisible (highlightInputsButton);

        styleToggle (highlightOutputsButton, juce::Colour (0xffffb86c));
        highlightOutputsButton.setTooltip ("Highlight links leaving the selected node");
        highlightOutputsButton.setToggleState (true, juce::dontSendNotification);
        highlightOutputsButton.onClick = [this]
        {
            if (cloud != nullptr)
                cloud->setHighlightOutputs (highlightOutputsButton.getToggleState());
        };
        addAndMakeVisible (highlightOutputsButton);

        auto paramCallback = [this] (const juce::String& id, double value)
        {
            setParam (id, value);
        };

        dtKnob.setup ("Delay Time", {}, 0.0, 2000.0, 0.1, " ms", 0.5, paramCallback);
        mfKnob.setup ("Mod Freq", {}, 0.0, 10.0, 0.001, " Hz", 0.5, paramCallback);
        mdKnob.setup ("Mod Depth", {}, 0.0, 0.8, 0.001, "", 0.5, paramCallback);
        mwKnob.setup ("Mod Wave", {}, 0.0, 1.0, 0.001, "", 0.0, paramCallback);
        edgeKnob.setup ("Gain", {}, 0.0, 1.0, 0.001, "", 0.0, paramCallback);
        outputKnob.setup ("Output Gain", EchoMatrixIds::outputGain(),
                          0.0, 2.0, 0.01, "", 0.0, paramCallback);
        mixKnob.setup ("Effect Mix", EchoMatrixIds::effectMix(),
                       0.0, 1.0, 0.001, "", 0.0, paramCallback);

        addAndMakeVisible (dtKnob);
        addAndMakeVisible (mfKnob);
        addAndMakeVisible (mdKnob);
        addAndMakeVisible (mwKnob);
        addAndMakeVisible (edgeKnob);
        addAndMakeVisible (outputKnob);
        addAndMakeVisible (mixKnob);

        styleToggle (syncButton, juce::Colour (0xff4a90e2));
        syncButton.setTooltip ("Sync this delay to the host tempo");
        syncButton.onClick = [this] { onSyncToggled(); };
        addAndMakeVisible (syncButton);

        divisionBox.setTextWhenNothingSelected ("Division");
        divisionBox.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff111827));
        divisionBox.setColour (juce::ComboBox::textColourId, juce::Colours::white);
        divisionBox.setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4a5e));
        divisionBox.setColour (juce::ComboBox::arrowColourId, juce::Colours::white.withAlpha (0.7f));
        for (int i = 0; i < EchoMatrixSync::numDivisions; ++i)
            divisionBox.addItem (EchoMatrixSync::divisionName (i), i + 1);
        divisionBox.onChange = [this] { onDivisionChanged(); };
        addAndMakeVisible (divisionBox);

        bpmLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.68f));
        bpmLabel.setFont (11.5f);
        bpmLabel.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (bpmLabel);

        syncInfo.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        syncInfo.setFont (11.0f);
        syncInfo.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (syncInfo);

        styleButton (resetNodeButton);
        resetNodeButton.onClick = [this] { resetSelection(); };
        addAndMakeVisible (resetNodeButton);

        styleButton (templatesButton);
        styleButton (randomButton);
        styleButton (copyButton);
        styleButton (pasteButton);
        styleButton (addTapButton);
        styleButton (undoButton);

        templatesButton.setTooltip ("Load a structural patch template");
        randomButton.setTooltip ("Generate a stable, audible random patch");
        copyButton.setTooltip ("Copy the selected delay and its routing");
        pasteButton.setTooltip ("Paste the copied delay into the selected unit");
        addTapButton.setTooltip ("Duplicate the selected delay into the next free unit");
        undoButton.setTooltip ("Undo the last patch change");

        templatesButton.onClick = [this] { showTemplatesMenu(); };
        randomButton.onClick = [this] { showRandomMenu(); };
        copyButton.onClick = [this] { copyDelay (selectedNode, true); };
        pasteButton.onClick = [this] { pasteDelay (selectedNode, true); };
        addTapButton.onClick = [this] { duplicateDelay (selectedNode, true); };
        undoButton.onClick = [this] { undo(); };

        addAndMakeVisible (templatesButton);
        addAndMakeVisible (randomButton);
        addAndMakeVisible (copyButton);
        addAndMakeVisible (pasteButton);
        addAndMakeVisible (addTapButton);
        addAndMakeVisible (undoButton);

        styleToggle (lockTimesButton, juce::Colour (0xff4a90e2));
        styleToggle (lockRoutingButton, juce::Colour (0xff6ee7b7));
        styleToggle (lockModButton, juce::Colour (0xffffb86c));

        lockTimesButton.setTooltip ("Keep the current delay times when generating a new patch");
        lockRoutingButton.setTooltip ("Keep the current matrix routing when generating a new patch");
        lockModButton.setTooltip ("Keep the current modulation settings when generating a new patch");

        addAndMakeVisible (lockTimesButton);
        addAndMakeVisible (lockRoutingButton);
        addAndMakeVisible (lockModButton);

        styleToggle (morphButton, juce::Colour (0xff35d0c0));
        morphButton.setTooltip ("Morph between two presets with a single control");
        morphButton.onClick = [this] { setMorphMode (morphButton.getToggleState()); };
        addAndMakeVisible (morphButton);

        for (auto* box : { &morphACombo, &morphBCombo })
        {
            box->setTextWhenNothingSelected ("Select preset...");
            box->setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff111827));
            box->setColour (juce::ComboBox::textColourId, juce::Colours::white);
            box->setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4a5e));
            box->setColour (juce::ComboBox::arrowColourId, juce::Colours::white.withAlpha (0.7f));
            addAndMakeVisible (*box);
        }

        morphACombo.onChange = [this] { onMorphEndpointChanged (true); };
        morphBCombo.onChange = [this] { onMorphEndpointChanged (false); };

        for (auto* label : { &morphALabel, &morphBLabel })
        {
            label->setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
            label->setFont (juce::Font (12.5f, juce::Font::bold));
            label->setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (*label);
        }

        morphALabel.setText ("Preset A", juce::dontSendNotification);
        morphBLabel.setText ("Preset B", juce::dontSendNotification);

        morphAmount.setSliderStyle (juce::Slider::LinearHorizontal);
        morphAmount.setRange (0.0, 100.0, 0.1);
        morphAmount.setValue (0.0, juce::dontSendNotification);
        morphAmount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 22);
        morphAmount.setTextValueSuffix (" %");
        morphAmount.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff1b2430));
        morphAmount.setColour (juce::Slider::trackColourId, juce::Colour (0xff35d0c0));
        morphAmount.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        morphAmount.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
        morphAmount.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff111827));
        morphAmount.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0xff3a4a5e));
        morphAmount.setTooltip ("Blend from Preset A (0 %) to Preset B (100 %)");
        morphAmount.setScrollWheelEnabled (false);
        morphAmount.onDragStart = [this]
        {
            if (morphA.valid && morphB.valid && ! updatingMorphControls)
            {
                pushUndo();
                morphApplyPending = false;
            }
        };
        morphAmount.onDragEnd = [this] { flushPendingMorph(); };
        morphAmount.onValueChange = [this]
        {
            if (updatingMorphControls || ! morphActive)
                return;

            if (! (morphA.valid && morphB.valid))
                return;

            // Coalesce to the 30 Hz timer: one parameter sweep per tick.
            morphApplyPending = true;
            refreshMorphControls();
        };
        addAndMakeVisible (morphAmount);

        morphInfo.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.66f));
        morphInfo.setFont (11.5f);
        morphInfo.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (morphInfo);

        styleButton (morphSwapButton);
        morphSwapButton.setTooltip ("Swap Preset A and Preset B");
        morphSwapButton.onClick = [this] { swapMorphEndpoints(); };
        addAndMakeVisible (morphSwapButton);

        buildFactoryPresets();
        presetDirectory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("EchoMatrix")
                              .getChildFile ("Presets");
        presetDirectory.createDirectory();

        templateDirectory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                .getChildFile ("EchoMatrix")
                                .getChildFile ("Templates");
        templateDirectory.createDirectory();
        buildFactoryTemplates();
        refreshTemplateList();

        refreshPresetList (-1);

        const auto restoredPresetName = processor.getPresetName();
        if (restoredPresetName.isNotEmpty())
        {
            setPresetNameText (restoredPresetName);

            for (int i = 0; i < (int) presetEntries.size(); ++i)
            {
                if (presetEntries[(size_t) i].name == restoredPresetName)
                {
                    presetBox.setSelectedId (i + 1, juce::dontSendNotification);
                    break;
                }
            }
        }
        else if ((! processor.fStateUI.fRestored || processor.hasPresetNameState())
                 && ! presetEntries.empty())
        {
            // No preset is assigned yet: make the first entry in the list the
            // default. Do not record an undo step for this initial load.
            presetBox.setSelectedId (1, juce::dontSendNotification);
            loadSelectedPreset (false);
        }

        selectNone();
        cloud->refreshModel();
        updateMorphVisibility();
        updateToolbarState();
        startTimerHz (30);
    }

    ~EchoMatrixCustomEditor() override
    {
        stopTimer();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff0d1117));

        g.setColour (juce::Colour (0xff1b2430));
        g.fillRect (0, 0, getWidth(), 52);

        g.setColour (juce::Colour (0xff263241));
        g.fillRect (0, 51, getWidth(), 1);

        const int tabsWidth = juce::jmax (100, getWidth() - 292 - 20);
        g.setColour (juce::Colour (0xff121a23));
        g.fillRect (10, 52, tabsWidth, 38);

        g.setColour (juce::Colour (0xff263241));
        g.fillRect (10, 89, tabsWidth, 1);

        const int inspectorX = getWidth() - 292;
        g.setColour (juce::Colour (0xff1b2430));
        g.fillRect (inspectorX, 52, 1, getHeight() - 52);

        if (morphActive)
        {
            g.setColour (juce::Colour (0xff121a23));
            g.fillRoundedRectangle (juce::Rectangle<float> ((float) inspectorX + 7.0f, 142.0f,
                                                            (float) (getWidth() - inspectorX - 15),
                                                            (float) juce::jmax (0, getHeight() - 176 - 142)),
                                    6.0f);
        }
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (52);

        presetLabel.setBounds (top.removeFromLeft (52).reduced (5, 12));
        categoryLabel.setBounds (top.removeFromLeft (68).reduced (4, 12));
        categoryBox.setBounds (top.removeFromLeft (104).reduced (4, 9));
        presetBox.setBounds (top.removeFromLeft (300).reduced (4, 9));
        saveButton.setBounds (top.removeFromLeft (60).reduced (4, 9));
        deleteButton.setBounds (top.removeFromLeft (66).reduced (4, 9));
        initButton.setBounds (top.removeFromLeft (50).reduced (4, 9));
        showZeroButton.setBounds (top.removeFromLeft (82).reduced (4, 9));
        resetViewButton.setBounds (top.removeFromLeft (88).reduced (4, 9));
        statusLabel.setBounds (top.reduced (6, 9));

        const int inspectorWidth = 292;
        const int tabsWidth = juce::jmax (100, getWidth() - inspectorWidth - 20);

        auto toolbar = juce::Rectangle<int> (10, 52, tabsWidth, 38);
        templatesButton.setBounds (toolbar.removeFromLeft (86).reduced (4, 7));
        randomButton.setBounds (toolbar.removeFromLeft (76).reduced (4, 7));
        copyButton.setBounds (toolbar.removeFromLeft (58).reduced (4, 7));
        pasteButton.setBounds (toolbar.removeFromLeft (58).reduced (4, 7));
        addTapButton.setBounds (toolbar.removeFromLeft (66).reduced (4, 7));
        undoButton.setBounds (toolbar.removeFromLeft (58).reduced (4, 7));

        lockModButton.setBounds (toolbar.removeFromRight (72).reduced (4, 7));
        lockRoutingButton.setBounds (toolbar.removeFromRight (80).reduced (4, 7));
        lockTimesButton.setBounds (toolbar.removeFromRight (80).reduced (4, 7));

        tabs.setBounds (10, 94, tabsWidth, juce::jmax (100, getHeight() - 104));

        const int ix = getWidth() - inspectorWidth + 8;
        const int iw = inspectorWidth - 16;

        inspectorTitle.setBounds (ix, 62, iw, 26);
        inspectorInfo.setBounds (ix, 90, iw, 52);

        morphButton.setBounds (ix + iw - 74, 63, 74, 22);

        const int morphTop = 146;
        morphALabel.setBounds (ix, morphTop, iw, 16);
        morphACombo.setBounds (ix, morphTop + 18, iw, 26);
        morphBLabel.setBounds (ix, morphTop + 52, iw, 16);
        morphBCombo.setBounds (ix, morphTop + 70, iw, 26);
        morphAmount.setBounds (ix, morphTop + 106, iw, 54);
        morphInfo.setBounds (ix, morphTop + 166, iw, 64);
        morphSwapButton.setBounds (ix, morphTop + 236, 98, 26);

        highlightLabel.setBounds (ix, 146, 64, 24);
        highlightInputsButton.setBounds (ix + 64, 146, 82, 24);
        highlightOutputsButton.setBounds (ix + 148, 146, 92, 24);

        const int knobWidth = (iw - 8) / 2;
        const int knobHeight = 110;
        dtKnob.setBounds (ix, 176, knobWidth, knobHeight);
        mfKnob.setBounds (ix + knobWidth + 8, 176, knobWidth, knobHeight);
        mdKnob.setBounds (ix, 290, knobWidth, knobHeight);
        mwKnob.setBounds (ix + knobWidth + 8, 290, knobWidth, knobHeight);

        syncButton.setBounds (ix, 410, 84, 24);
        divisionBox.setBounds (ix + 92, 410, iw - 92, 24);
        bpmLabel.setBounds (ix, 438, iw, 18);
        syncInfo.setBounds (ix, 458, iw, 18);

        edgeKnob.setBounds (ix + 20, 188, iw - 40, 128);

        const int outputKnobWidth = (iw - 48) / 2;
        mixKnob.setBounds (ix + 16, getHeight() - 168, outputKnobWidth, 112);
        outputKnob.setBounds (ix + 24 + outputKnobWidth, getHeight() - 168,
                              outputKnobWidth, 112);

        resetNodeButton.setBounds (ix, getHeight() - 40, 92, 26);
    }

    void timerCallback() override
    {
        if (cloud != nullptr)
        {
            cloud->tick (1.0 / 30.0);
            cloud->refreshModel();
        }

        if (grid != nullptr)
            grid->refresh();

        refreshInspectorValues();

        if (morphApplyPending)
            flushPendingMorph();

        if (! morphActive && selectedNode >= 0 && selectedNode < 6)
            refreshSyncControls (selectedNode);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress ('z', juce::ModifierKeys::commandModifier, 0))
        {
            undo();
            return true;
        }

        if (key == juce::KeyPress ('c', juce::ModifierKeys::commandModifier, 0))
        {
            copyDelay (selectedNode, true);
            return true;
        }

        if (key == juce::KeyPress ('v', juce::ModifierKeys::commandModifier, 0))
        {
            pasteDelay (selectedNode, true);
            return true;
        }

        return false;
    }

private:
    void styleButton (juce::TextButton& button)
    {
        button.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff1b2430));
        button.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff35d0c0));
        button.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.85f));
        button.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    }

    void styleToggle (juce::ToggleButton& button, juce::Colour tickColour)
    {
        button.setColour (juce::ToggleButton::textColourId, juce::Colours::white.withAlpha (0.82f));
        button.setColour (juce::ToggleButton::tickColourId, tickColour);
    }

    double getParam (const juce::String& id) const
    {
        return (double) processor.fStateUI.getParamValue (id.toStdString());
    }

    void setParam (const juce::String& id, double value)
    {
        const auto path = id.toStdString();
        if (auto* zone = processor.fStateUI.getParamZone (path))
        {
            *zone = (FAUSTFLOAT) value;
            processor.fParameterUI.updateAllZones();
            refreshAll();
        }
    }

    void refreshAll()
    {
        if (cloud != nullptr)
        {
            cloud->refreshModel();
            cloud->repaint();
        }
        if (grid != nullptr)
            grid->refresh();
        refreshInspectorValues();
        if (selectedNode >= 0 && selectedNode < 6)
            refreshSyncControls (selectedNode);
        updateToolbarState();
    }

    EchoMatrixPatch::ParamMap currentValues() const
    {
        EchoMatrixPatch::ParamMap values;

        for (const auto& item : processor.fStateUI.getMap())
            values[juce::String (item.first)] = (float) *item.second;

        return values;
    }

    struct PatchState
    {
        EchoMatrixPatch::ParamMap values;
        std::array<EchoMatrixSync::State, 6> sync {};
    };

    PatchState currentPatchState() const
    {
        PatchState state;
        state.values = currentValues();
        state.sync = processor.getDelaySyncStates();
        return state;
    }

    void applyPatchState (const PatchState& state, bool resetFirst)
    {
        processor.setDelaySyncStates (state.sync);
        applyPresetValues (state.values, resetFirst);
        processor.applyDelaySyncIfNeeded (true);
    }

    void pushUndo()
    {
        undoStack.push_back (currentPatchState());

        if (undoStack.size() > 32)
            undoStack.erase (undoStack.begin());

        updateToolbarState();
    }

    void undo()
    {
        if (undoStack.empty())
        {
            statusLabel.setText ("Nothing to undo", juce::dontSendNotification);
            return;
        }

        if (morphActive)
            setMorphMode (false);

        auto state = undoStack.back();
        undoStack.pop_back();
        applyPatchState (state, true);
        selectNone();
        clearPresetSelection();
        updateToolbarState();
        statusLabel.setText ("Undo", juce::dontSendNotification);
    }

    void updateToolbarState()
    {
        const bool delaySelected = selectedNode >= 0 && selectedNode < 6;
        copyButton.setEnabled (delaySelected);
        pasteButton.setEnabled (delaySelected && delayClipboard.valid);
        addTapButton.setEnabled (delaySelected);
        undoButton.setEnabled (! undoStack.empty());
    }

    void setPresetNameText (const juce::String& name)
    {
        presetNameEditor.setText (name, juce::dontSendNotification);
        processor.setPresetName (name);
    }

    void clearPresetSelection()
    {
        updatingPresetList = true;
        presetBox.setSelectedId (0, juce::dontSendNotification);
        presetBox.setText ("Select preset...", juce::dontSendNotification);
        updatingPresetList = false;
    }

    static std::array<bool, 6> activeUnits (const EchoMatrixPatch::ParamMap& values)
    {
        std::array<bool, 6> active {};

        for (int unit = 0; unit < 6; ++unit)
        {
            if (EchoMatrixPatch::valueOf (values, EchoMatrixIds::delayTime (unit), 0.0f) > 0.001f)
                active[(size_t) unit] = true;

            for (int source = 0; source < 8; ++source)
                if (EchoMatrixPatch::valueOf (values,
                                              EchoMatrixIds::matrix (source, unit), 0.0f) > 0.0005f)
                    active[(size_t) unit] = true;

            for (int destination = 0; destination < 8; ++destination)
                if (EchoMatrixPatch::valueOf (values,
                                              EchoMatrixIds::matrix (unit, destination), 0.0f) > 0.0005f)
                    active[(size_t) unit] = true;
        }

        return active;
    }

    static void copySection (EchoMatrixPatch::ParamMap& destination,
                             const EchoMatrixPatch::ParamMap& source,
                             bool times, bool routing, bool modulation)
    {
        for (int unit = 0; unit < 6; ++unit)
        {
            if (times)
                destination[EchoMatrixIds::delayTime (unit)] =
                    EchoMatrixPatch::valueOf (source, EchoMatrixIds::delayTime (unit), 0.0f);

            if (modulation)
            {
                destination[EchoMatrixIds::modFreq (unit)] =
                    EchoMatrixPatch::valueOf (source, EchoMatrixIds::modFreq (unit), 0.05f);
                destination[EchoMatrixIds::modDepth (unit)] =
                    EchoMatrixPatch::valueOf (source, EchoMatrixIds::modDepth (unit), 0.0f);
                destination[EchoMatrixIds::modWave (unit)] =
                    EchoMatrixPatch::valueOf (source, EchoMatrixIds::modWave (unit), 0.5f);
            }
        }

        if (routing)
        {
            for (int sourceUnit = 0; sourceUnit < 8; ++sourceUnit)
                for (int destinationUnit = 0; destinationUnit < 8; ++destinationUnit)
                    destination[EchoMatrixIds::matrix (sourceUnit, destinationUnit)] =
                        EchoMatrixPatch::valueOf (source,
                                                  EchoMatrixIds::matrix (sourceUnit, destinationUnit),
                                                  0.0f);
        }
    }

    void selectNone()
    {
        selectedNode = -1;
        selectedSource = selectedDestination = -1;
        if (cloud != nullptr)
            cloud->setSelection (-1, -1, -1);

        if (morphActive)
        {
            updateToolbarState();
            return;
        }

        dtKnob.setVisible (false);
        mfKnob.setVisible (false);
        mdKnob.setVisible (false);
        mwKnob.setVisible (false);
        edgeKnob.setVisible (false);
        resetNodeButton.setVisible (false);
        syncButton.setVisible (false);
        divisionBox.setVisible (false);
        bpmLabel.setVisible (false);
        syncInfo.setVisible (false);

        inspectorTitle.setText ("EchoMatrix", juce::dontSendNotification);
        inspectorInfo.setText ("Select a delay or connection to edit it.\n"
                              "Drag the background to rotate, scroll to zoom.",
                              juce::dontSendNotification);
        refreshInspectorValues();
        updateToolbarState();
    }

    void selectNode (int node)
    {
        selectedNode = node;
        selectedSource = selectedDestination = -1;
        if (cloud != nullptr)
            cloud->setSelection (node, -1, -1);

        if (morphActive)
        {
            updateToolbarState();
            return;
        }

        const bool delay = node >= 0 && node < 6;
        dtKnob.setVisible (delay);
        mfKnob.setVisible (delay);
        mdKnob.setVisible (delay);
        mwKnob.setVisible (delay);
        edgeKnob.setVisible (false);
        resetNodeButton.setVisible (delay);
        syncButton.setVisible (delay);
        divisionBox.setVisible (delay);
        bpmLabel.setVisible (delay);
        syncInfo.setVisible (delay);

        if (delay)
        {
            dtKnob.setParamId (EchoMatrixIds::delay (node, "Delay_Time", "DT"));
            mfKnob.setParamId (EchoMatrixIds::delay (node, "ModFreq", "MF"));
            mdKnob.setParamId (EchoMatrixIds::delay (node, "ModDepth", "MD"));
            mwKnob.setParamId (EchoMatrixIds::delay (node, "ModWave", "MW"));
            refreshSyncControls (node);
        }

        inspectorTitle.setText (delay ? "Delay U" + juce::String (node)
                                      : (node == 6 ? "L - Left Port" : "R - Right Port"),
                                 juce::dontSendNotification);
        refreshInspectorValues();
        updateToolbarState();
    }

    void selectEdge (int source, int destination)
    {
        selectedNode = -1;
        selectedSource = source;
        selectedDestination = destination;
        if (cloud != nullptr)
            cloud->setSelection (-1, source, destination);

        if (morphActive)
        {
            updateToolbarState();
            return;
        }

        dtKnob.setVisible (false);
        mfKnob.setVisible (false);
        mdKnob.setVisible (false);
        mwKnob.setVisible (false);
        edgeKnob.setVisible (true);
        resetNodeButton.setVisible (true);
        syncButton.setVisible (false);
        divisionBox.setVisible (false);
        bpmLabel.setVisible (false);
        syncInfo.setVisible (false);

        edgeKnob.setParamId (EchoMatrixIds::matrix (source, destination));
        edgeKnob.setTitleText (EchoMatrixIds::displayUnit (source)
                               + " to " + EchoMatrixIds::displayUnit (destination));
        inspectorTitle.setText ("Connection", juce::dontSendNotification);
        refreshInspectorValues();
        updateToolbarState();
    }

    void refreshInspectorValues()
    {
        outputKnob.refresh (getParam (EchoMatrixIds::outputGain()));
        mixKnob.refresh (getParam (EchoMatrixIds::effectMix()));

        if (morphActive)
            return;

        if (selectedNode >= 0 && selectedNode < 6)
        {
            const int node = selectedNode;
            dtKnob.refresh (getParam (EchoMatrixIds::delay (node, "Delay_Time", "DT")));
            mfKnob.refresh (getParam (EchoMatrixIds::delay (node, "ModFreq", "MF")));
            mdKnob.refresh (getParam (EchoMatrixIds::delay (node, "ModDepth", "MD")));
            mwKnob.refresh (getParam (EchoMatrixIds::delay (node, "ModWave", "MW")));

            const double dt = getParam (EchoMatrixIds::delay (node, "Delay_Time", "DT"));
            const double md = getParam (EchoMatrixIds::delay (node, "ModDepth", "MD"));
            const double low = juce::jlimit (0.1, 2000.0, dt * (1.0 - md));
            const double high = juce::jlimit (0.1, 2000.0, dt * (1.0 + md));

            inspectorInfo.setText (juce::String::formatted ("Base delay: %.1f ms\nMod range: %.1f - %.1f ms\n",
                                                            dt, low, high)
                                   + "Status: "
                                   + (cloud != nullptr ? cloud->stateTextForNode (node)
                                                      : juce::String()),
                                   juce::dontSendNotification);
        }
        else if (selectedNode >= 6)
        {
            inspectorInfo.setText ("Stereo port. Route it with matrix connections.\n"
                                   "L = left, R = right.",
                                   juce::dontSendNotification);
        }
        else if (selectedSource >= 0)
        {
            const double gain = getParam (EchoMatrixIds::matrix (selectedSource, selectedDestination));
            edgeKnob.refresh (gain);
            inspectorInfo.setText (EchoMatrixIds::displayUnit (selectedSource)
                                   + " to " + EchoMatrixIds::displayUnit (selectedDestination)
                                   + "\nGain: " + juce::String::formatted ("%.3f", gain),
                                   juce::dontSendNotification);
        }
        else
        {
            inspectorInfo.setText ("Select a delay or connection to edit it.\n"
                                   "Drag the background to rotate, scroll to zoom.",
                                   juce::dontSendNotification);
        }
    }

    void refreshSyncControls (int unit)
    {
        if (unit < 0 || unit >= 6)
            return;

        const auto state = processor.getDelaySyncStates()[(size_t) unit];
        updatingSyncControls = true;

        if (syncButton.getToggleState() != state.enabled)
            syncButton.setToggleState (state.enabled, juce::dontSendNotification);

        const int divisionId = state.division + 1;
        if (! divisionBox.isPopupActive())
        {
            if (divisionBox.getSelectedId() != divisionId)
                divisionBox.setSelectedId (divisionId, juce::dontSendNotification);

            divisionBox.setEnabled (state.enabled);
        }

        dtKnob.setEnabled (! state.enabled);

        updatingSyncControls = false;

        const double bpm = processor.getHostBpm();
        const bool hostValid = processor.hasHostBpm();
        bpmLabel.setText ("Host BPM: " + juce::String (bpm, 1)
                              + (hostValid ? juce::String() : " (default)"),
                          juce::dontSendNotification);

        if (state.enabled)
        {
            const double ms = EchoMatrixSync::divisionMs (state.division, bpm);
            auto text = juce::String (EchoMatrixSync::divisionName (state.division))
                      + " = " + juce::String (ms, 1) + " ms";

            if (EchoMatrixSync::isClamped (state.division, bpm))
                text += " (clamped)";

            syncInfo.setText (text, juce::dontSendNotification);
        }
        else
        {
            syncInfo.setText ("Free time: "
                                  + juce::String (getParam (EchoMatrixIds::delayTime (unit)), 1)
                                  + " ms",
                              juce::dontSendNotification);
        }
    }

    void onSyncToggled()
    {
        if (updatingSyncControls || selectedNode < 0 || selectedNode >= 6)
            return;

        pushUndo();
        auto states = processor.getDelaySyncStates();
        auto& state = states[(size_t) selectedNode];
        state.enabled = syncButton.getToggleState();

        if (state.enabled
            && (state.division < 0 || state.division >= EchoMatrixSync::numDivisions))
            state.division = EchoMatrixSync::defaultDivision;

        processor.setDelaySyncStates (states);
        clearPresetSelection();
        refreshAll();
        refreshSyncControls (selectedNode);

        statusLabel.setText (state.enabled
                                 ? "Delay " + EchoMatrixIds::displayUnit (selectedNode)
                                       + " synced to " + EchoMatrixSync::divisionName (state.division)
                                 : "Delay " + EchoMatrixIds::displayUnit (selectedNode)
                                       + " free time",
                             juce::dontSendNotification);
    }

    void onDivisionChanged()
    {
        if (updatingSyncControls || selectedNode < 0 || selectedNode >= 6)
            return;

        const int division = divisionBox.getSelectedId() - 1;
        if (division < 0 || division >= EchoMatrixSync::numDivisions)
            return;

        auto states = processor.getDelaySyncStates();
        auto& state = states[(size_t) selectedNode];

        if (! state.enabled || state.division == division)
            return;

        pushUndo();
        state.division = division;
        processor.setDelaySyncStates (states);
        clearPresetSelection();
        refreshAll();
        refreshSyncControls (selectedNode);
        statusLabel.setText ("Delay " + EchoMatrixIds::displayUnit (selectedNode)
                                 + " sync: " + EchoMatrixSync::divisionName (division),
                             juce::dontSendNotification);
    }

    void resetSelection()
    {
        if (! ((selectedNode >= 0 && selectedNode < 6) || selectedSource >= 0))
            return;

        pushUndo();

        if (selectedNode >= 0 && selectedNode < 6)
        {
            auto sync = processor.getDelaySyncStates();
            sync[(size_t) selectedNode] = {};
            processor.setDelaySyncStates (sync);

            setParam (EchoMatrixIds::delay (selectedNode, "Delay_Time", "DT"), 0.0);
            setParam (EchoMatrixIds::delay (selectedNode, "ModFreq", "MF"), 0.05);
            setParam (EchoMatrixIds::delay (selectedNode, "ModDepth", "MD"), 0.0);
            setParam (EchoMatrixIds::delay (selectedNode, "ModWave", "MW"), 0.5);
        }
        else if (selectedSource >= 0)
        {
            setParam (EchoMatrixIds::matrix (selectedSource, selectedDestination), 0.0);
        }
    }

    void resetAll()
    {
        applyPresetValues (EchoMatrixPatch::basicStereoDelay(), true);
        processor.applyDelaySyncIfNeeded (true);
    }

    void loadInit()
    {
        if (morphActive)
            setMorphMode (false);

        pushUndo();
        processor.setDelaySyncStates ({});
        resetAll();
        selectNone();
        if (cloud != nullptr)
            cloud->resetView();
        presetBox.setSelectedId (1, juce::dontSendNotification);
        setPresetNameText ("Init");
        statusLabel.setText ("Initialized to basic stereo delay", juce::dontSendNotification);
    }

    struct DelayClipboard
    {
        bool valid = false;
        int sourceUnit = -1;
        float delayMs = 0.0f;
        float modFreq = 0.05f;
        float modDepth = 0.0f;
        float modWave = 0.5f;
        EchoMatrixSync::State sync;
        std::array<float, 8> incoming {};
        std::array<float, 8> outgoing {};
    };

    DelayClipboard delayClipboard;

    void copyDelay (int node, bool includeRouting)
    {
        if (node < 0 || node >= 6)
            return;

        delayClipboard.valid = true;
        delayClipboard.sourceUnit = node;
        delayClipboard.delayMs = (float) getParam (EchoMatrixIds::delayTime (node));
        delayClipboard.modFreq = (float) getParam (EchoMatrixIds::modFreq (node));
        delayClipboard.modDepth = (float) getParam (EchoMatrixIds::modDepth (node));
        delayClipboard.modWave = (float) getParam (EchoMatrixIds::modWave (node));
        delayClipboard.sync = processor.getDelaySyncStates()[(size_t) node];

        for (int source = 0; source < 8; ++source)
            delayClipboard.incoming[(size_t) source] =
                (float) getParam (EchoMatrixIds::matrix (source, node));

        for (int destination = 0; destination < 8; ++destination)
            delayClipboard.outgoing[(size_t) destination] =
                (float) getParam (EchoMatrixIds::matrix (node, destination));

        statusLabel.setText ("Copied delay " + EchoMatrixIds::displayUnit (node)
                                 + (includeRouting ? " + routing" : " settings"),
                             juce::dontSendNotification);
        updateToolbarState();
    }

    void pasteDelay (int target, bool includeRouting)
    {
        if (target < 0 || target >= 6 || ! delayClipboard.valid)
            return;

        pushUndo();

        auto sync = processor.getDelaySyncStates();
        sync[(size_t) target] = delayClipboard.sync;
        processor.setDelaySyncStates (sync);

        EchoMatrixPatch::ParamMap values;
        EchoMatrixPatch::setDelay (values, target,
                                   delayClipboard.delayMs,
                                   delayClipboard.modFreq,
                                   delayClipboard.modDepth,
                                   delayClipboard.modWave);

        if (includeRouting)
        {
            for (int source = 0; source < 8; ++source)
                values[EchoMatrixIds::matrix (source, target)] = 0.0f;

            for (int destination = 0; destination < 8; ++destination)
                values[EchoMatrixIds::matrix (target, destination)] = 0.0f;

            for (int source = 0; source < 8; ++source)
            {
                const int mappedSource = source == delayClipboard.sourceUnit ? target : source;
                values[EchoMatrixIds::matrix (mappedSource, target)] =
                    delayClipboard.incoming[(size_t) source];
            }

            for (int destination = 0; destination < 8; ++destination)
            {
                const int mappedDestination = destination == delayClipboard.sourceUnit ? target
                                                                                        : destination;
                values[EchoMatrixIds::matrix (target, mappedDestination)] =
                    delayClipboard.outgoing[(size_t) destination];
            }

            auto merged = currentValues();
            for (const auto& item : values)
                merged[item.first] = item.second;

            auto m = EchoMatrixPatch::readMatrix (merged);
            EchoMatrixPatch::normaliseMatrix (m);
            EchoMatrixPatch::writeMatrix (merged, m);
            applyPresetValues (merged, false);
        }
        else
        {
            applyPresetValues (values, false);
        }

        processor.applyDelaySyncIfNeeded (true);
        clearPresetSelection();
        selectNode (target);
        statusLabel.setText ("Pasted delay into " + EchoMatrixIds::displayUnit (target),
                             juce::dontSendNotification);
    }

    int findFreeDelay (int excludeUnit = -1) const
    {
        for (int unit = 0; unit < 6; ++unit)
        {
            if (unit == excludeUnit)
                continue;

            bool used = getParam (EchoMatrixIds::delayTime (unit)) > 0.001;

            for (int source = 0; source < 8 && ! used; ++source)
                used = getParam (EchoMatrixIds::matrix (source, unit)) > 0.0005;

            for (int destination = 0; destination < 8 && ! used; ++destination)
                used = getParam (EchoMatrixIds::matrix (unit, destination)) > 0.0005;

            if (! used)
                return unit;
        }

        return -1;
    }

    void duplicateDelay (int source, bool offsetTime)
    {
        if (source < 0 || source >= 6)
            return;

        const int target = findFreeDelay (source);
        if (target < 0)
        {
            statusLabel.setText ("No free delay for a new tap", juce::dontSendNotification);
            return;
        }

        copyDelay (source, true);

        pushUndo();

        auto sync = processor.getDelaySyncStates();
        sync[(size_t) target] = delayClipboard.sync;

        if (offsetTime && sync[(size_t) target].enabled)
            sync[(size_t) target].division = juce::jlimit (
                0, EchoMatrixSync::numDivisions - 1,
                sync[(size_t) target].division + 1);

        processor.setDelaySyncStates (sync);

        EchoMatrixPatch::ParamMap values;
        float newTime = delayClipboard.delayMs;

        if (offsetTime)
            newTime = sync[(size_t) target].enabled
                        ? (float) EchoMatrixSync::divisionMs (sync[(size_t) target].division,
                                                              processor.getHostBpm())
                        : (newTime > 0.0f ? juce::jlimit (20.0f, 2000.0f, newTime * 1.5f)
                                          : 250.0f);

        EchoMatrixPatch::setDelay (values, target,
                                   newTime,
                                   delayClipboard.modFreq,
                                   delayClipboard.modDepth,
                                   delayClipboard.modWave);

        for (int unit = 0; unit < 8; ++unit)
        {
            const int mappedSource = unit == delayClipboard.sourceUnit ? target : unit;
            if (delayClipboard.incoming[(size_t) unit] > 0.0005f)
                values[EchoMatrixIds::matrix (mappedSource, target)] =
                    delayClipboard.incoming[(size_t) unit] * 0.8f;

            const int mappedDestination = unit == delayClipboard.sourceUnit ? target : unit;
            if (delayClipboard.outgoing[(size_t) unit] > 0.0005f)
                values[EchoMatrixIds::matrix (target, mappedDestination)] =
                    delayClipboard.outgoing[(size_t) unit] * 0.8f;
        }

        bool hasInput = false;
        bool hasOutput = false;
        for (int unit = 0; unit < 8; ++unit)
        {
            if (unit != target
                && values.count (EchoMatrixIds::matrix (unit, target)) > 0
                && values[EchoMatrixIds::matrix (unit, target)] > 0.0005f)
                hasInput = true;

            if (unit != target
                && values.count (EchoMatrixIds::matrix (target, unit)) > 0
                && values[EchoMatrixIds::matrix (target, unit)] > 0.0005f)
                hasOutput = true;
        }

        if (! hasInput)
            values[EchoMatrixIds::matrix (6, target)] = 0.8f;

        if (! hasOutput)
        {
            values[EchoMatrixIds::matrix (target, 6)] = 0.6f;
            values[EchoMatrixIds::matrix (target, 7)] = 0.6f;
        }

        auto merged = currentValues();
        for (const auto& item : values)
            merged[item.first] = item.second;

        auto m = EchoMatrixPatch::readMatrix (merged);
        EchoMatrixPatch::normaliseMatrix (m);
        EchoMatrixPatch::writeMatrix (merged, m);
        applyPresetValues (merged, false);
        processor.applyDelaySyncIfNeeded (true);

        clearPresetSelection();
        selectNode (target);
        statusLabel.setText ("Added tap " + EchoMatrixIds::displayUnit (target),
                             juce::dontSendNotification);
    }

    std::array<float, 8> matrixRowClipboard {};
    int matrixRowClipboardSource = -1;
    bool hasMatrixRowClipboard = false;

    std::array<float, 8> matrixColumnClipboard {};
    int matrixColumnClipboardDestination = -1;
    bool hasMatrixColumnClipboard = false;

    void copyMatrixRow (int source)
    {
        if (source < 0 || source >= 8)
            return;

        for (int destination = 0; destination < 8; ++destination)
            matrixRowClipboard[(size_t) destination] =
                (float) getParam (EchoMatrixIds::matrix (source, destination));

        matrixRowClipboardSource = source;
        hasMatrixRowClipboard = true;
        statusLabel.setText ("Copied matrix row " + EchoMatrixIds::displayUnit (source),
                             juce::dontSendNotification);
    }

    void copyMatrixColumn (int destination)
    {
        if (destination < 0 || destination >= 8)
            return;

        for (int source = 0; source < 8; ++source)
            matrixColumnClipboard[(size_t) source] =
                (float) getParam (EchoMatrixIds::matrix (source, destination));

        matrixColumnClipboardDestination = destination;
        hasMatrixColumnClipboard = true;
        statusLabel.setText ("Copied matrix column " + EchoMatrixIds::displayUnit (destination),
                             juce::dontSendNotification);
    }

    void pasteMatrixRow (int source)
    {
        if (source < 0 || source >= 8 || ! hasMatrixRowClipboard)
            return;

        pushUndo();
        EchoMatrixPatch::ParamMap values;

        for (int destination = 0; destination < 8; ++destination)
            values[EchoMatrixIds::matrix (source, destination)] =
                matrixRowClipboard[(size_t) destination];

        applyPresetValues (values, false);
        clearPresetSelection();
        statusLabel.setText ("Pasted matrix row " + EchoMatrixIds::displayUnit (source),
                             juce::dontSendNotification);
    }

    void pasteMatrixColumn (int destination)
    {
        if (destination < 0 || destination >= 8 || ! hasMatrixColumnClipboard)
            return;

        pushUndo();
        EchoMatrixPatch::ParamMap values;

        for (int source = 0; source < 8; ++source)
            values[EchoMatrixIds::matrix (source, destination)] =
                matrixColumnClipboard[(size_t) source];

        applyPresetValues (values, false);
        clearPresetSelection();
        statusLabel.setText ("Pasted matrix column " + EchoMatrixIds::displayUnit (destination),
                             juce::dontSendNotification);
    }

    void clearMatrixRow (int source)
    {
        if (source < 0 || source >= 8)
            return;

        pushUndo();
        EchoMatrixPatch::ParamMap values;

        for (int destination = 0; destination < 8; ++destination)
            values[EchoMatrixIds::matrix (source, destination)] = 0.0f;

        applyPresetValues (values, false);
        clearPresetSelection();
        statusLabel.setText ("Cleared matrix row " + EchoMatrixIds::displayUnit (source),
                             juce::dontSendNotification);
    }

    void clearMatrixColumn (int destination)
    {
        if (destination < 0 || destination >= 8)
            return;

        pushUndo();
        EchoMatrixPatch::ParamMap values;

        for (int source = 0; source < 8; ++source)
            values[EchoMatrixIds::matrix (source, destination)] = 0.0f;

        applyPresetValues (values, false);
        clearPresetSelection();
        statusLabel.setText ("Cleared matrix column " + EchoMatrixIds::displayUnit (destination),
                             juce::dontSendNotification);
    }

    void clearMatrix()
    {
        pushUndo();
        EchoMatrixPatch::ParamMap values;

        for (int source = 0; source < 8; ++source)
            for (int destination = 0; destination < 8; ++destination)
                values[EchoMatrixIds::matrix (source, destination)] = 0.0f;

        applyPresetValues (values, false);
        clearPresetSelection();
        statusLabel.setText ("Cleared matrix routing", juce::dontSendNotification);
    }

    void normaliseMatrix()
    {
        pushUndo();
        auto values = currentValues();
        auto m = EchoMatrixPatch::readMatrix (values);
        EchoMatrixPatch::normaliseMatrix (m);
        EchoMatrixPatch::writeMatrix (values, m);
        applyPresetValues (values, false);
        clearPresetSelection();
        statusLabel.setText ("Normalised matrix", juce::dontSendNotification);
    }

    struct FactoryPreset
    {
        juce::String name;
        EchoMatrixPresets::Category category = EchoMatrixPresets::Category::uncategorised;
        std::map<juce::String, float> values;
        std::array<EchoMatrixSync::State, 6> sync {};
    };

    void buildFactoryPresets()
    {
        factoryPresets.clear();

        for (int index = 0; index < EchoMatrixFactoryPresets::count; ++index)
        {
            auto xml = juce::XmlDocument::parse (juce::String (EchoMatrixFactoryPresets::xml[index]));
            if (xml == nullptr)
            {
                jassertfalse;
                continue;
            }

            EchoMatrixPresets::ParsedPreset parsed;
            if (! EchoMatrixPresets::parseElement (*xml, parsed) || parsed.name.isEmpty())
            {
                jassertfalse;
                continue;
            }

            FactoryPreset preset;
            preset.name = parsed.name;
            preset.category = parsed.category;
            preset.values = std::move (parsed.values);
            preset.sync = parsed.sync;
            factoryPresets.push_back (std::move (preset));
        }

        std::sort (factoryPresets.begin(), factoryPresets.end(),
                   [] (const FactoryPreset& a, const FactoryPreset& b)
                   {
                       const int orderA = EchoMatrixPresets::sortOrder (a.category);
                       const int orderB = EchoMatrixPresets::sortOrder (b.category);
                       if (orderA != orderB)
                           return orderA < orderB;

                       return a.name.compareIgnoreCase (b.name) < 0;
                   });
    }

    struct PatchTemplate
    {
        juce::String name;
        juce::String description;
        EchoMatrixPatch::ParamMap values;
        std::array<EchoMatrixSync::State, 6> sync {};
    };

    struct TemplateEntry
    {
        juce::String name;
        juce::String description;
        int factoryIndex = -1;
        juce::File file;
    };

    std::vector<PatchTemplate> factoryTemplates;
    std::vector<TemplateEntry> templateEntries;
    juce::File templateDirectory;

    void buildFactoryTemplates()
    {
        factoryTemplates.clear();

        auto add = [this] (const juce::String& name,
                           const juce::String& description,
                           const EchoMatrixPatch::ParamMap& values,
                           const std::array<EchoMatrixSync::State, 6>& sync = {})
        {
            PatchTemplate preset;
            preset.name = name;
            preset.description = description;
            preset.values = values;
            preset.sync = sync;
            factoryTemplates.push_back (preset);
        };

        for (const auto* presetName : { "Simple Stereo Delay", "Ping Pong Delay", "Chorus Into Delay" })
        {
            const auto it = std::find_if (factoryPresets.begin(), factoryPresets.end(),
                                          [presetName] (const FactoryPreset& preset)
                                          {
                                              return preset.name == presetName;
                                          });

            if (it != factoryPresets.end())
                add (it->name, "Factory preset patch", it->values, it->sync);
        }

        auto finish = [] (EchoMatrixPatch::ParamMap& values)
        {
            auto m = EchoMatrixPatch::readMatrix (values);
            EchoMatrixPatch::normaliseMatrix (m);
            EchoMatrixPatch::ensureAudible (m, 0);
            EchoMatrixPatch::writeMatrix (values, m);
        };

        {
            EchoMatrixPatch::ParamMap v;
            v[EchoMatrixIds::outputGain()] = 0.9f;
            EchoMatrixPatch::setDelay (v, 0, 375.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 1, 500.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 2, 250.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 3, 750.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setGain (v, 6, 0, 0.8f);
            EchoMatrixPatch::setGain (v, 7, 1, 0.8f);
            EchoMatrixPatch::setGain (v, 6, 2, 0.5f);
            EchoMatrixPatch::setGain (v, 7, 3, 0.5f);
            EchoMatrixPatch::setGain (v, 0, 6, 0.6f);
            EchoMatrixPatch::setGain (v, 1, 7, 0.6f);
            EchoMatrixPatch::setGain (v, 2, 6, 0.5f);
            EchoMatrixPatch::setGain (v, 3, 7, 0.5f);
            EchoMatrixPatch::setGain (v, 0, 0, 0.35f);
            EchoMatrixPatch::setGain (v, 1, 1, 0.35f);
            EchoMatrixPatch::setGain (v, 2, 2, 0.30f);
            EchoMatrixPatch::setGain (v, 3, 3, 0.30f);
            EchoMatrixPatch::setGain (v, 6, 6, 0.7f);
            EchoMatrixPatch::setGain (v, 7, 7, 0.7f);
            finish (v);
            add ("4-Tap Rhythmic",
                 "Four tempo-related taps with gentle feedback", v);
        }

        {
            EchoMatrixPatch::ParamMap v;
            v[EchoMatrixIds::outputGain()] = 0.9f;
            EchoMatrixPatch::setDelay (v, 0, 120.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 1, 240.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 2, 480.0f, 0.05f, 0.03f, 0.5f);
            EchoMatrixPatch::setGain (v, 6, 0, 0.9f);
            EchoMatrixPatch::setGain (v, 0, 1, 0.6f);
            EchoMatrixPatch::setGain (v, 1, 2, 0.55f);
            EchoMatrixPatch::setGain (v, 2, 6, 0.7f);
            EchoMatrixPatch::setGain (v, 2, 7, 0.5f);
            EchoMatrixPatch::setGain (v, 2, 0, 0.2f);
            EchoMatrixPatch::setGain (v, 6, 6, 0.6f);
            EchoMatrixPatch::setGain (v, 7, 7, 0.6f);
            finish (v);
            add ("Series 3 Delays",
                 "Increasing taps in series with a short regeneration loop", v);
        }

        {
            EchoMatrixPatch::ParamMap v;
            v[EchoMatrixIds::outputGain()] = 0.9f;
            EchoMatrixPatch::setDelay (v, 0, 187.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 1, 250.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 2, 375.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 3, 500.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setGain (v, 6, 0, 0.7f);
            EchoMatrixPatch::setGain (v, 7, 1, 0.7f);
            EchoMatrixPatch::setGain (v, 6, 2, 0.6f);
            EchoMatrixPatch::setGain (v, 7, 3, 0.6f);
            EchoMatrixPatch::setGain (v, 0, 6, 0.6f);
            EchoMatrixPatch::setGain (v, 1, 7, 0.6f);
            EchoMatrixPatch::setGain (v, 2, 6, 0.5f);
            EchoMatrixPatch::setGain (v, 3, 7, 0.5f);
            EchoMatrixPatch::setGain (v, 0, 0, 0.4f);
            EchoMatrixPatch::setGain (v, 1, 1, 0.4f);
            EchoMatrixPatch::setGain (v, 2, 2, 0.4f);
            EchoMatrixPatch::setGain (v, 3, 3, 0.4f);
            EchoMatrixPatch::setGain (v, 6, 6, 0.7f);
            EchoMatrixPatch::setGain (v, 7, 7, 0.7f);
            finish (v);
            add ("Parallel 4 Taps",
                 "Four parallel taps spread across a rhythmic grid", v);
        }

        {
            EchoMatrixPatch::ParamMap v;
            v[EchoMatrixIds::outputGain()] = 0.9f;
            EchoMatrixPatch::setDelay (v, 0, 250.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 1, 375.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setGain (v, 6, 0, 0.9f);
            EchoMatrixPatch::setGain (v, 7, 1, 0.9f);
            EchoMatrixPatch::setGain (v, 0, 1, 0.45f);
            EchoMatrixPatch::setGain (v, 1, 0, 0.45f);
            EchoMatrixPatch::setGain (v, 0, 0, 0.2f);
            EchoMatrixPatch::setGain (v, 1, 1, 0.2f);
            EchoMatrixPatch::setGain (v, 0, 6, 0.65f);
            EchoMatrixPatch::setGain (v, 1, 7, 0.65f);
            EchoMatrixPatch::setGain (v, 6, 6, 0.7f);
            EchoMatrixPatch::setGain (v, 7, 7, 0.7f);
            finish (v);
            add ("Cross Feedback",
                 "Two delay lines with stereo cross-feedback", v);
        }

        {
            EchoMatrixPatch::ParamMap v;
            v[EchoMatrixIds::outputGain()] = 0.9f;
            EchoMatrixPatch::setDelay (v, 0, 180.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 1, 320.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 2, 540.0f, 0.05f, 0.02f, 0.5f);
            EchoMatrixPatch::setGain (v, 6, 0, 0.8f);
            EchoMatrixPatch::setGain (v, 7, 1, 0.8f);
            EchoMatrixPatch::setGain (v, 0, 2, 0.5f);
            EchoMatrixPatch::setGain (v, 1, 2, 0.4f);
            EchoMatrixPatch::setGain (v, 2, 0, 0.25f);
            EchoMatrixPatch::setGain (v, 2, 6, 0.6f);
            EchoMatrixPatch::setGain (v, 0, 7, 0.3f);
            EchoMatrixPatch::setGain (v, 1, 6, 0.3f);
            EchoMatrixPatch::setGain (v, 0, 0, 0.2f);
            EchoMatrixPatch::setGain (v, 1, 1, 0.2f);
            EchoMatrixPatch::setGain (v, 6, 6, 0.65f);
            EchoMatrixPatch::setGain (v, 7, 7, 0.65f);
            finish (v);
            add ("Sparse Network",
                 "Three delays with a small feedback network", v);
        }

        {
            EchoMatrixPatch::ParamMap v;
            v[EchoMatrixIds::outputGain()] = 0.9f;
            EchoMatrixPatch::setDelay (v, 0, 375.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 1, 500.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 2, 250.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setDelay (v, 3, 750.0f, 0.05f, 0.0f, 0.5f);
            EchoMatrixPatch::setGain (v, 6, 0, 0.8f);
            EchoMatrixPatch::setGain (v, 7, 1, 0.8f);
            EchoMatrixPatch::setGain (v, 6, 2, 0.5f);
            EchoMatrixPatch::setGain (v, 7, 3, 0.5f);
            EchoMatrixPatch::setGain (v, 0, 6, 0.6f);
            EchoMatrixPatch::setGain (v, 1, 7, 0.6f);
            EchoMatrixPatch::setGain (v, 2, 6, 0.5f);
            EchoMatrixPatch::setGain (v, 3, 7, 0.5f);
            EchoMatrixPatch::setGain (v, 0, 0, 0.35f);
            EchoMatrixPatch::setGain (v, 1, 1, 0.35f);
            EchoMatrixPatch::setGain (v, 2, 2, 0.30f);
            EchoMatrixPatch::setGain (v, 3, 3, 0.30f);
            EchoMatrixPatch::setGain (v, 6, 6, 0.7f);
            EchoMatrixPatch::setGain (v, 7, 7, 0.7f);
            finish (v);

            std::array<EchoMatrixSync::State, 6> sync {};
            sync[0] = { true, 7 };   // 1/8 dotted
            sync[1] = { true, 8 };   // 1/4
            sync[2] = { true, 5 };   // 1/8
            sync[3] = { true, 10 };  // 1/4 dotted
            add ("Tempo-Synced 4-Tap",
                 "Four host-tempo-synced taps", v, sync);
        }
    }

    juce::String readTemplateName (const juce::File& file) const
    {
        juce::XmlDocument document (file);
        if (auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixTemplate"))
        {
            const auto name = xml->getStringAttribute ("name");
            if (name.isNotEmpty())
                return name;
        }

        return file.getFileNameWithoutExtension();
    }

    juce::String readTemplateDescription (const juce::File& file) const
    {
        juce::XmlDocument document (file);
        if (auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixTemplate"))
        {
            const auto description = xml->getStringAttribute ("description");
            if (description.isNotEmpty())
                return description;
        }

        return "User template";
    }

    void refreshTemplateList()
    {
        templateEntries.clear();

        for (int i = 0; i < (int) factoryTemplates.size(); ++i)
            templateEntries.push_back ({ factoryTemplates[(size_t) i].name,
                                         factoryTemplates[(size_t) i].description,
                                         i, {} });

        juce::Array<juce::File> files;
        templateDirectory.findChildFiles (files, juce::File::findFiles, false,
                                          "*.echomatrix-template.xml");
        files.sort();

        for (const auto& file : files)
            templateEntries.push_back ({ readTemplateName (file),
                                         readTemplateDescription (file),
                                         -1, file });
    }

    bool loadTemplateValues (int index, EchoMatrixPatch::ParamMap& values,
                             std::array<EchoMatrixSync::State, 6>& sync) const
    {
        if (index < 0 || index >= (int) templateEntries.size())
            return false;

        const auto& entry = templateEntries[(size_t) index];

        if (entry.factoryIndex >= 0
            && entry.factoryIndex < (int) factoryTemplates.size())
        {
            values = factoryTemplates[(size_t) entry.factoryIndex].values;
            sync = factoryTemplates[(size_t) entry.factoryIndex].sync;
            return true;
        }

        juce::XmlDocument document (entry.file);
        auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixTemplate");
        if (xml == nullptr)
            return false;

        for (auto* child = xml->getFirstChildElement(); child != nullptr;
             child = child->getNextElement())
        {
            if (child->hasTagName ("PARAM"))
            {
                const auto id = child->getStringAttribute ("id");
                if (id.isNotEmpty())
                    values[id] = (float) child->getStringAttribute ("value").getDoubleValue();
            }
            else if (child->hasTagName ("SYNC"))
            {
                const int unit = child->getIntAttribute ("unit", -1);
                if (unit >= 0 && unit < 6)
                {
                    auto& state = sync[(size_t) unit];
                    state.enabled = child->getBoolAttribute ("enabled", false);
                    state.division = juce::jlimit (0, EchoMatrixSync::numDivisions - 1,
                                                   child->getIntAttribute ("division",
                                                                           EchoMatrixSync::defaultDivision));
                }
            }
        }

        return true;
    }

    void saveCurrentAsTemplate()
    {
        auto name = presetNameEditor.getText().trim();
        if (name.isEmpty())
            name = "User Template";

        const auto safeName = sanitisePresetName (name);
        const auto file = templateDirectory.getChildFile (safeName + ".echomatrix-template.xml");

        if (! templateDirectory.exists() && ! templateDirectory.createDirectory().wasOk())
        {
            statusLabel.setText ("Could not create template folder", juce::dontSendNotification);
            return;
        }

        juce::XmlElement root ("EchoMatrixTemplate");
        root.setAttribute ("name", name);
        root.setAttribute ("description", "User template");
        root.setAttribute ("version", 1);

        for (const auto& item : processor.fStateUI.getMap())
        {
            auto* param = root.createNewChildElement ("PARAM");
            param->setAttribute ("id", juce::String (item.first));
            param->setAttribute ("value", (double) *item.second);
        }

        const auto syncStates = processor.getDelaySyncStates();
        for (int unit = 0; unit < 6; ++unit)
        {
            auto* sync = root.createNewChildElement ("SYNC");
            sync->setAttribute ("unit", unit);
            sync->setAttribute ("enabled", syncStates[(size_t) unit].enabled ? 1 : 0);
            sync->setAttribute ("division", syncStates[(size_t) unit].division);
        }

        if (! root.writeTo (file))
        {
            statusLabel.setText ("Could not write template file", juce::dontSendNotification);
            return;
        }

        refreshTemplateList();
        statusLabel.setText ("Saved template: " + name, juce::dontSendNotification);
    }

    void applyTemplate (int index, int mode)
    {
        if (index < 0 || index >= (int) templateEntries.size())
            return;

        if (morphActive)
            setMorphMode (false);

        EchoMatrixPatch::ParamMap templateValues;
        std::array<EchoMatrixSync::State, 6> templateSync {};

        if (! loadTemplateValues (index, templateValues, templateSync))
        {
            statusLabel.setText ("Could not load template", juce::dontSendNotification);
            return;
        }

        pushUndo();
        const auto before = currentPatchState();
        const auto name = templateEntries[(size_t) index].name;

        if (mode == 3)
        {
            auto merged = before.values;

            for (const auto& item : templateValues)
                if (EchoMatrixPatch::isMatrixId (item.first)
                    && item.second > 0.0005f)
                    merged[item.first] = item.second;

            auto m = EchoMatrixPatch::readMatrix (merged);
            EchoMatrixPatch::normaliseMatrix (m);
            EchoMatrixPatch::writeMatrix (merged, m);

            const auto active = activeUnits (merged);
            for (int unit = 0; unit < 6; ++unit)
                if (active[(size_t) unit]
                    && EchoMatrixPatch::valueOf (merged,
                                                 EchoMatrixIds::delayTime (unit), 0.0f) < 20.0f)
                    merged[EchoMatrixIds::delayTime (unit)] = 250.0f;

            processor.setDelaySyncStates (before.sync);
            applyPresetValues (merged, false);
        }
        else if (mode == 1)
        {
            // Keep Times means explicit times, so sync is turned off.
            processor.setDelaySyncStates ({});
            applyPresetValues (templateValues, true);

            EchoMatrixPatch::ParamMap times;
            for (int unit = 0; unit < 6; ++unit)
                times[EchoMatrixIds::delayTime (unit)] =
                    EchoMatrixPatch::valueOf (before.values,
                                              EchoMatrixIds::delayTime (unit), 0.0f);
            applyPresetValues (times, false);
        }
        else
        {
            processor.setDelaySyncStates (templateSync);
            applyPresetValues (templateValues, true);

            if (mode == 2)
            {
                EchoMatrixPatch::ParamMap modulation;
                for (int unit = 0; unit < 6; ++unit)
                {
                    modulation[EchoMatrixIds::modFreq (unit)] =
                        EchoMatrixPatch::valueOf (before.values,
                                                  EchoMatrixIds::modFreq (unit), 0.05f);
                    modulation[EchoMatrixIds::modDepth (unit)] =
                        EchoMatrixPatch::valueOf (before.values,
                                                  EchoMatrixIds::modDepth (unit), 0.0f);
                    modulation[EchoMatrixIds::modWave (unit)] =
                        EchoMatrixPatch::valueOf (before.values,
                                                  EchoMatrixIds::modWave (unit), 0.5f);
                }
                applyPresetValues (modulation, false);
            }
        }

        processor.applyDelaySyncIfNeeded (true);

        selectNone();
        if (cloud != nullptr)
            cloud->resetView();

        clearPresetSelection();
        setPresetNameText (name);
        statusLabel.setText ("Applied template: " + name, juce::dontSendNotification);
    }

    void showTemplatesMenu()
    {
        refreshTemplateList();

        juce::PopupMenu replaceMenu;
        juce::PopupMenu keepTimesMenu;
        juce::PopupMenu keepModMenu;
        juce::PopupMenu mergeMenu;

        for (int i = 0; i < (int) templateEntries.size(); ++i)
        {
            const auto name = templateEntries[(size_t) i].name;
            replaceMenu.addItem (1000 + i, name);
            keepTimesMenu.addItem (2000 + i, name);
            keepModMenu.addItem (3000 + i, name);
            mergeMenu.addItem (4000 + i, name);
        }

        juce::PopupMenu menu;
        menu.addSubMenu ("Replace Patch", replaceMenu);
        menu.addSubMenu ("Keep Times", keepTimesMenu);
        menu.addSubMenu ("Keep Modulation", keepModMenu);
        menu.addSubMenu ("Merge Routing", mergeMenu);
        menu.addSeparator();
        menu.addItem (9001, "Save Current as Template...");
        menu.addItem (9002, "Open Templates Folder");

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&templatesButton),
                            [safe] (int result)
                            {
                                if (safe.getComponent() == nullptr || result == 0)
                                    return;

                                if (result == 9001)
                                {
                                    safe->saveCurrentAsTemplate();
                                    return;
                                }

                                if (result == 9002)
                                {
                                    safe->templateDirectory.revealToUser();
                                    return;
                                }

                                if (result >= 1000)
                                    safe->applyTemplate (result % 1000, result / 1000 - 1);
                            });
    }

    enum RandomTopology
    {
        topologyParallel = 0,
        topologyPingPong,
        topologySeries,
        topologyChorusDelay,
        topologyCrossNetwork
    };

    juce::int64 lastRandomSeed = 0;
    int lastRandomMode = 0;
    juce::String lastRandomSummary;
    PatchState lastRandomBase;
    bool hasLastRandomBase = false;

    static juce::String topologyName (int topology)
    {
        switch (topology)
        {
            case topologyParallel:    return "Parallel";
            case topologyPingPong:    return "Ping-Pong";
            case topologySeries:      return "Series";
            case topologyChorusDelay: return "Chorus-Delay";
            case topologyCrossNetwork:return "Cross-Network";
        }

        return "Random";
    }

    int chooseTopology (juce::Random& rng) const
    {
        const int weights[] = { 30, 25, 15, 15, 15 };
        const int choice = rng.nextInt (100);
        int total = 0;

        for (int i = 0; i < 5; ++i)
        {
            total += weights[i];
            if (choice < total)
                return i;
        }

        return topologyParallel;
    }

    void buildTopology (EchoMatrixPatch::Matrix& m, juce::Random& rng,
                        int topology, int& taps, std::array<float, 6>& times,
                        double bpm) const
    {
        for (auto& row : m)
            row.fill (0.0f);

        times.fill (0.0f);

        const float dry = EchoMatrixPatch::randomRange (rng, 0.55f, 0.80f);
        m[6][6] = dry;
        m[7][7] = dry;

        if (topology == topologyChorusDelay)
            taps = 4;

        if (topology == topologyParallel)
        {
            for (int i = 0; i < taps; ++i)
            {
                const int input = (i % 2 == 0) ? 6 : 7;
                const int output = (i % 2 == 0) ? 6 : 7;
                m[input][i] = EchoMatrixPatch::randomRange (rng, 0.55f, 0.90f);
                m[i][output] = EchoMatrixPatch::randomRange (rng, 0.45f, 0.75f);
                m[i][i] = EchoMatrixPatch::randomRange (rng, 0.20f, 0.45f);
                times[i] = EchoMatrixPatch::musicalDivisionMs (rng, bpm, -1);
            }

            if (taps >= 2 && rng.nextFloat() < 0.6f)
            {
                m[0][1] = EchoMatrixPatch::randomRange (rng, 0.15f, 0.30f);
                m[1][0] = EchoMatrixPatch::randomRange (rng, 0.15f, 0.30f);
            }
        }
        else if (topology == topologyPingPong)
        {
            m[6][0] = 0.9f;
            m[7][1] = 0.9f;

            for (int i = 0; i + 1 < taps; ++i)
                m[i][i + 1] = EchoMatrixPatch::randomRange (rng, 0.30f, 0.55f);

            m[taps - 1][0] = EchoMatrixPatch::randomRange (rng, 0.12f, 0.30f);

            for (int i = 0; i < taps; ++i)
                m[i][(i % 2 == 0) ? 6 : 7] =
                    EchoMatrixPatch::randomRange (rng, 0.50f, 0.75f);

            const float base = EchoMatrixPatch::musicalDivisionMs (rng, bpm, 4);
            for (int i = 0; i < taps; ++i)
                times[i] = base;
        }
        else if (topology == topologySeries)
        {
            m[6][0] = 0.9f;

            for (int i = 0; i + 1 < taps; ++i)
                m[i][i + 1] = EchoMatrixPatch::randomRange (rng, 0.40f, 0.65f);

            m[taps - 1][6] = EchoMatrixPatch::randomRange (rng, 0.55f, 0.80f);
            m[taps - 1][7] = EchoMatrixPatch::randomRange (rng, 0.30f, 0.50f);
            m[taps - 1][0] = EchoMatrixPatch::randomRange (rng, 0.12f, 0.28f);

            const float base = EchoMatrixPatch::musicalDivisionMs (rng, bpm, 2);
            for (int i = 0; i < taps; ++i)
                times[i] = juce::jlimit (20.0f, 2000.0f, base * (float) (i + 1));
        }
        else if (topology == topologyChorusDelay)
        {
            m[6][0] = 0.9f;
            m[7][1] = 0.9f;
            m[0][2] = EchoMatrixPatch::randomRange (rng, 0.60f, 0.80f);
            m[1][3] = EchoMatrixPatch::randomRange (rng, 0.60f, 0.80f);
            m[2][2] = EchoMatrixPatch::randomRange (rng, 0.25f, 0.45f);
            m[3][3] = EchoMatrixPatch::randomRange (rng, 0.25f, 0.45f);
            m[2][6] = EchoMatrixPatch::randomRange (rng, 0.60f, 0.80f);
            m[3][7] = EchoMatrixPatch::randomRange (rng, 0.60f, 0.80f);
            m[0][6] = 0.15f;
            m[1][7] = 0.15f;

            times[0] = EchoMatrixPatch::randomRange (rng, 5.0f, 25.0f);
            times[1] = EchoMatrixPatch::randomRange (rng, 5.0f, 25.0f);
            times[2] = EchoMatrixPatch::randomRange (rng, 200.0f, 480.0f);
            times[3] = EchoMatrixPatch::randomRange (rng, 200.0f, 480.0f);
        }
        else
        {
            m[6][0] = 0.8f;
            m[7][1] = 0.8f;

            for (int i = 0; i + 1 < taps; ++i)
                m[i][i + 1] = EchoMatrixPatch::randomRange (rng, 0.25f, 0.50f);

            if (taps >= 3)
            {
                m[0][taps - 1] = EchoMatrixPatch::randomRange (rng, 0.12f, 0.28f);
                m[taps - 1][1] = EchoMatrixPatch::randomRange (rng, 0.12f, 0.28f);
            }

            for (int i = 0; i < taps; ++i)
            {
                m[i][(i % 2 == 0) ? 6 : 7] =
                    EchoMatrixPatch::randomRange (rng, 0.45f, 0.70f);

                if (rng.nextFloat() < 0.5f)
                    m[i][i] = EchoMatrixPatch::randomRange (rng, 0.12f, 0.30f);

                times[i] = EchoMatrixPatch::musicalDivisionMs (rng, bpm, -1);
            }
        }

        EchoMatrixPatch::normaliseMatrix (m);
        EchoMatrixPatch::ensureAudible (m, 0);
    }

    void applyRandomModulation (EchoMatrixPatch::ParamMap& values,
                                juce::Random& rng, int topology, int taps,
                                const std::array<float, 6>& times) const
    {
        for (int unit = 0; unit < 6; ++unit)
        {
            if (unit >= taps)
            {
                values[EchoMatrixIds::modFreq (unit)] = 0.05f;
                values[EchoMatrixIds::modDepth (unit)] = 0.0f;
                values[EchoMatrixIds::modWave (unit)] = 0.5f;
                continue;
            }

            const bool shortDelay = times[(size_t) unit] < 50.0f;
            const bool force = topology == topologyChorusDelay && unit < 2;
            const bool use = force
                             || rng.nextFloat() < (shortDelay ? 0.75f : 0.35f);

            values[EchoMatrixIds::modFreq (unit)] =
                EchoMatrixPatch::randomModFreq (rng, shortDelay);
            values[EchoMatrixIds::modDepth (unit)] =
                use ? EchoMatrixPatch::randomModDepth (rng, shortDelay, 1.0f) : 0.0f;
            values[EchoMatrixIds::modWave (unit)] =
                EchoMatrixPatch::randomRange (rng, 0.25f, 0.75f);
        }
    }

    EchoMatrixPatch::ParamMap makeRandomPatch (juce::Random& rng, int& topology,
                                               int& taps, juce::String& summary,
                                               double bpm) const
    {
        topology = chooseTopology (rng);
        taps = 2 + rng.nextInt (4);

        EchoMatrixPatch::Matrix m {};
        std::array<float, 6> times {};
        buildTopology (m, rng, topology, taps, times, bpm);

        auto values = currentValues();

        for (int unit = 0; unit < 6; ++unit)
            EchoMatrixPatch::setDelay (values, unit, 0.0f, 0.05f, 0.0f, 0.5f);

        for (int source = 0; source < 8; ++source)
            for (int destination = 0; destination < 8; ++destination)
                EchoMatrixPatch::setGain (values, source, destination, 0.0f);

        values[EchoMatrixIds::outputGain()] = 0.9f;
        EchoMatrixPatch::writeMatrix (values, m);

        for (int unit = 0; unit < taps; ++unit)
            values[EchoMatrixIds::delayTime (unit)] = times[(size_t) unit];

        applyRandomModulation (values, rng, topology, taps, times);

        summary = topologyName (topology) + " " + juce::String (taps) + "-Tap";
        return values;
    }

    void mutatePatch (EchoMatrixPatch::ParamMap& values, juce::Random& rng,
                      bool lockTimes, bool lockRouting, bool lockMod,
                      const std::array<EchoMatrixSync::State, 6>& sync) const
    {
        if (! lockTimes)
        {
            for (int unit = 0; unit < 6; ++unit)
            {
                if (sync[(size_t) unit].enabled)
                    continue;

                const float current = EchoMatrixPatch::valueOf (
                    values, EchoMatrixIds::delayTime (unit), 0.0f);

                if (current > 0.0f)
                    values[EchoMatrixIds::delayTime (unit)] =
                        juce::jlimit (20.0f, 2000.0f,
                                      current * EchoMatrixPatch::randomRange (rng, 0.85f, 1.15f));
            }
        }

        if (! lockRouting)
        {
            bool hasUsableDelay = false;
            for (int unit = 0; unit < 6; ++unit)
                hasUsableDelay = hasUsableDelay
                                  || EchoMatrixPatch::valueOf (values,
                                                               EchoMatrixIds::delayTime (unit),
                                                               0.0f) > 0.001f;

            const auto currentMatrix = EchoMatrixPatch::readMatrix (values);
            if (! hasUsableDelay || ! EchoMatrixPatch::isAudible (currentMatrix))
            {
                values[EchoMatrixIds::delayTime (0)] = 250.0f;
                values[EchoMatrixIds::matrix (6, 0)] = 0.8f;
                values[EchoMatrixIds::matrix (0, 6)] = 0.65f;
                values[EchoMatrixIds::matrix (6, 6)] = 0.5f;
                values[EchoMatrixIds::matrix (7, 7)] = 0.5f;
            }
        }

        if (! lockMod)
        {
            for (int unit = 0; unit < 6; ++unit)
            {
                const float delayMs = EchoMatrixPatch::valueOf (
                    values, EchoMatrixIds::delayTime (unit), 0.0f);

                if (delayMs <= 0.001f)
                    continue;

                const bool shortDelay = delayMs < 50.0f;
                values[EchoMatrixIds::modDepth (unit)] =
                    rng.nextFloat() < 0.65f
                        ? EchoMatrixPatch::randomModDepth (rng, shortDelay, 1.0f)
                        : 0.0f;
                values[EchoMatrixIds::modFreq (unit)] =
                    EchoMatrixPatch::randomModFreq (rng, shortDelay);
                values[EchoMatrixIds::modWave (unit)] =
                    EchoMatrixPatch::randomRange (rng, 0.25f, 0.75f);
            }
        }

        if (! lockRouting)
        {
            for (int source = 0; source < 8; ++source)
            {
                for (int destination = 0; destination < 8; ++destination)
                {
                    const auto id = EchoMatrixIds::matrix (source, destination);
                    const float gain = EchoMatrixPatch::valueOf (values, id, 0.0f);

                    if (gain > 0.0005f)
                        values[id] = juce::jlimit (0.0f, 1.0f,
                                                   gain * EchoMatrixPatch::randomRange (rng, 0.80f, 1.20f));
                }
            }

            const int flips = 1 + rng.nextInt (2);
            for (int i = 0; i < flips; ++i)
            {
                const int source = rng.nextInt (8);
                const int destination = rng.nextInt (8);

                if (source == destination && source >= 6)
                    continue;

                values[EchoMatrixIds::matrix (source, destination)] =
                    rng.nextFloat() < 0.5f
                        ? 0.0f
                        : EchoMatrixPatch::randomRange (rng, 0.20f, 0.55f);
            }

            auto m = EchoMatrixPatch::readMatrix (values);
            EchoMatrixPatch::normaliseMatrix (m);
            EchoMatrixPatch::ensureAudible (m, 0);
            EchoMatrixPatch::writeMatrix (values, m);

            if (! lockTimes
                && EchoMatrixPatch::valueOf (values,
                                             EchoMatrixIds::delayTime (0), 0.0f) < 20.0f)
                values[EchoMatrixIds::delayTime (0)] = 250.0f;
        }
    }

    void randomize (int mode, bool saveAfter)
    {
        const bool repeat = mode == 6;

        if (repeat)
        {
            if (lastRandomSeed == 0)
                return;

            mode = lastRandomMode;
        }

        if (mode == 7)
        {
            mode = 1;
            saveAfter = true;
        }

        if (morphActive)
            setMorphMode (false);

        if ((mode == 3 && lockRoutingButton.getToggleState())
            || (mode == 4 && lockTimesButton.getToggleState())
            || (mode == 5 && lockModButton.getToggleState()))
        {
            statusLabel.setText ("That section is locked", juce::dontSendNotification);
            return;
        }

        const juce::int64 seed = repeat ? lastRandomSeed
                                        : juce::Time::currentTimeMillis();
        juce::Random rng (seed);

        auto baseState = currentPatchState();

        if (repeat && hasLastRandomBase)
            baseState = lastRandomBase;

        auto values = baseState.values;
        auto sync = baseState.sync;

        const double bpm = processor.hasHostBpm() ? processor.getHostBpm() : 120.0;
        juce::String summary;
        int topology = topologyParallel;
        int taps = 0;

        if (mode == 1)
        {
            values = makeRandomPatch (rng, topology, taps, summary, bpm);
            sync = {};

            if (lockRoutingButton.getToggleState())
                copySection (values, baseState.values, false, true, false);

            if (lockModButton.getToggleState())
                copySection (values, baseState.values, false, false, true);

            if (lockTimesButton.getToggleState())
            {
                copySection (values, baseState.values, true, false, false);
                sync = baseState.sync;
            }

            // Locked sections can leave a newly routed delay at 0 ms. Give any
            // active delay a usable time so the generated patch still speaks.
            const auto finalActive = activeUnits (values);
            for (int unit = 0; unit < 6; ++unit)
                if (finalActive[(size_t) unit]
                    && EchoMatrixPatch::valueOf (values,
                                                 EchoMatrixIds::delayTime (unit), 0.0f) < 20.0f)
                    values[EchoMatrixIds::delayTime (unit)] = 250.0f;
        }
        else if (mode == 2)
        {
            mutatePatch (values, rng,
                         lockTimesButton.getToggleState(),
                         lockRoutingButton.getToggleState(),
                         lockModButton.getToggleState(),
                         sync);
            summary = "Variation";
        }
        else if (mode == 3)
        {
            topology = chooseTopology (rng);
            taps = 2 + rng.nextInt (4);
            if (topology == topologyChorusDelay)
                taps = 4;

            EchoMatrixPatch::Matrix m {};
            std::array<float, 6> times {};
            buildTopology (m, rng, topology, taps, times, bpm);
            EchoMatrixPatch::writeMatrix (values, m);

            for (int unit = 0; unit < taps; ++unit)
                if (EchoMatrixPatch::valueOf (values,
                                              EchoMatrixIds::delayTime (unit), 0.0f) < 20.0f)
                    values[EchoMatrixIds::delayTime (unit)] = times[(size_t) unit];

            summary = "Routing " + topologyName (topology) + " "
                    + juce::String (taps) + "-Tap";
        }
        else if (mode == 4)
        {
            sync = {};
            auto active = activeUnits (values);
            bool anyActive = false;
            for (int unit = 0; unit < 6; ++unit)
                anyActive = anyActive || active[(size_t) unit];

            if (! anyActive)
            {
                active[0] = true;
                values[EchoMatrixIds::matrix (6, 0)] = 0.8f;
                values[EchoMatrixIds::matrix (0, 6)] = 0.65f;
                values[EchoMatrixIds::matrix (6, 6)] = 0.5f;
                values[EchoMatrixIds::matrix (7, 7)] = 0.5f;

                auto m = EchoMatrixPatch::readMatrix (values);
                EchoMatrixPatch::normaliseMatrix (m);
                EchoMatrixPatch::writeMatrix (values, m);
            }

            for (int unit = 0; unit < 6; ++unit)
                if (active[(size_t) unit])
                    values[EchoMatrixIds::delayTime (unit)] =
                        EchoMatrixPatch::musicalDivisionMs (rng, bpm, -1);

            summary = "Times";
        }
        else if (mode == 5)
        {
            std::array<float, 6> times {};
            for (int unit = 0; unit < 6; ++unit)
                times[(size_t) unit] = EchoMatrixPatch::valueOf (
                    values, EchoMatrixIds::delayTime (unit), 0.0f);

            applyRandomModulation (values, rng, topologyParallel, 6, times);
            summary = "Modulation";
        }

        if (! repeat)
        {
            lastRandomBase.values = baseState.values;
            lastRandomBase.sync = baseState.sync;
            hasLastRandomBase = true;
        }

        pushUndo();
        processor.setDelaySyncStates (sync);
        applyPresetValues (values, false);
        processor.applyDelaySyncIfNeeded (true);
        selectNone();
        if (cloud != nullptr)
            cloud->resetView();

        lastRandomSeed = seed;
        lastRandomMode = mode;
        lastRandomSummary = summary;

        clearPresetSelection();

        auto generatedName = "Random " + summary;
        if (generatedName.length() > 48)
            generatedName = generatedName.substring (0, 48);

        setPresetNameText (generatedName);
        statusLabel.setText (summary + " (seed "
                                 + juce::String (seed % 100000) + ")",
                             juce::dontSendNotification);

        if (saveAfter)
        {
            setPresetNameText (generatedName + " "
                                   + juce::String (seed % 100000));
            savePreset();
        }
    }

    void showRandomMenu()
    {
        juce::PopupMenu menu;
        menu.addItem (1, "New Random Patch");
        menu.addItem (2, "Variation of Current");
        menu.addSeparator();
        menu.addItem (3, "Randomize Routing");
        menu.addItem (4, "Randomize Times");
        menu.addItem (5, "Randomize Modulation");
        menu.addSeparator();
        menu.addItem (6, "Repeat Last Random", lastRandomSeed != 0);
        menu.addItem (7, "New Random Preset (save)");

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&randomButton),
                            [safe] (int result)
                            {
                                if (safe.getComponent() == nullptr || result == 0)
                                    return;

                                safe->randomize (result, result == 7);
                            });
    }

    void showNodeMenu (int node, juce::Point<int> screenPos)
    {
        const bool delay = node >= 0 && node < 6;

        juce::PopupMenu menu;
        menu.addItem (1, "Copy Settings", delay);
        menu.addItem (2, "Copy Settings + Routing", delay);
        menu.addItem (3, "Paste Settings", delay && delayClipboard.valid);
        menu.addItem (4, "Paste Settings + Routing", delay && delayClipboard.valid);
        menu.addSeparator();
        menu.addItem (5, "Duplicate Delay", delay);
        menu.addItem (6, "Add Tap (time x1.5)", delay);
        menu.addSeparator();
        menu.addItem (7, "Reset Delay", delay);

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);
        menu.showMenuAsync (
            juce::PopupMenu::Options().withTargetScreenArea (
                juce::Rectangle<int> (screenPos.x, screenPos.y, 1, 1)),
            [safe, node] (int result)
            {
                if (safe.getComponent() == nullptr || result == 0)
                    return;

                switch (result)
                {
                    case 1: safe->copyDelay (node, false); break;
                    case 2: safe->copyDelay (node, true); break;
                    case 3: safe->pasteDelay (node, false); break;
                    case 4: safe->pasteDelay (node, true); break;
                    case 5: safe->duplicateDelay (node, false); break;
                    case 6: safe->duplicateDelay (node, true); break;
                    case 7:
                        safe->selectNode (node);
                        safe->resetSelection();
                        break;
                }
            });
    }

    void showEdgeMenu (int source, int destination, juce::Point<int> screenPos)
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Clear Connection");
        menu.addItem (2, "Set Gain to 0.5");
        menu.addItem (3, "Set Gain to 1.0");
        menu.addSeparator();
        menu.addItem (4, "Select Source Node");
        menu.addItem (5, "Select Destination Node");

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);
        menu.showMenuAsync (
            juce::PopupMenu::Options().withTargetScreenArea (
                juce::Rectangle<int> (screenPos.x, screenPos.y, 1, 1)),
            [safe, source, destination] (int result)
            {
                if (safe.getComponent() == nullptr || result == 0)
                    return;

                if (result == 4)
                {
                    safe->selectNode (source);
                    return;
                }

                if (result == 5)
                {
                    safe->selectNode (destination);
                    return;
                }

                float gain = 0.0f;
                if (result == 2) gain = 0.5f;
                if (result == 3) gain = 1.0f;

                safe->pushUndo();
                EchoMatrixPatch::ParamMap values;
                values[EchoMatrixIds::matrix (source, destination)] = gain;
                safe->applyPresetValues (values, false);
                safe->clearPresetSelection();
                safe->selectEdge (source, destination);
            });
    }

    void showBackgroundMenu (juce::Point<int> screenPos)
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Paste Delay into First Free Unit", delayClipboard.valid);
        menu.addItem (2, "Undo", ! undoStack.empty());
        menu.addSeparator();
        menu.addItem (3, "Reset View");
        menu.addItem (4, "Clear All Routing");

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);
        menu.showMenuAsync (
            juce::PopupMenu::Options().withTargetScreenArea (
                juce::Rectangle<int> (screenPos.x, screenPos.y, 1, 1)),
            [safe] (int result)
            {
                if (safe.getComponent() == nullptr || result == 0)
                    return;

                if (result == 1)
                {
                    const int freeUnit = safe->findFreeDelay();
                    if (freeUnit >= 0)
                        safe->pasteDelay (freeUnit, true);
                    else
                        safe->statusLabel.setText ("All six delays are in use",
                                                   juce::dontSendNotification);
                }
                else if (result == 2)
                {
                    safe->undo();
                }
                else if (result == 3)
                {
                    if (safe->cloud != nullptr)
                        safe->cloud->resetView();
                }
                else if (result == 4)
                {
                    safe->clearMatrix();
                }
            });
    }

    void showMatrixCellMenu (int source, int destination, juce::Point<int> screenPos)
    {
        const auto sourceName = EchoMatrixIds::displayUnit (source);
        const auto destinationName = EchoMatrixIds::displayUnit (destination);

        juce::PopupMenu menu;
        menu.addItem (1, "Copy Row " + sourceName);
        menu.addItem (2, "Copy Column " + destinationName);
        menu.addItem (3, "Paste Row " + sourceName, hasMatrixRowClipboard);
        menu.addItem (4, "Paste Column " + destinationName, hasMatrixColumnClipboard);
        menu.addSeparator();
        menu.addItem (5, "Clear Row " + sourceName);
        menu.addItem (6, "Clear Column " + destinationName);
        menu.addSeparator();
        menu.addItem (7, "Clear Entire Matrix");
        menu.addItem (8, "Normalise Matrix");

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);
        menu.showMenuAsync (
            juce::PopupMenu::Options().withTargetScreenArea (
                juce::Rectangle<int> (screenPos.x, screenPos.y, 1, 1)),
            [safe, source, destination] (int result)
            {
                if (safe.getComponent() == nullptr || result == 0)
                    return;

                switch (result)
                {
                    case 1: safe->copyMatrixRow (source); break;
                    case 2: safe->copyMatrixColumn (destination); break;
                    case 3: safe->pasteMatrixRow (source); break;
                    case 4: safe->pasteMatrixColumn (destination); break;
                    case 5: safe->clearMatrixRow (source); break;
                    case 6: safe->clearMatrixColumn (destination); break;
                    case 7: safe->clearMatrix(); break;
                    case 8: safe->normaliseMatrix(); break;
                }
            });
    }

    struct PresetEntry
    {
        enum class Kind { init, factory, user };

        juce::String name;
        Kind kind = Kind::init;
        int factoryIndex = -1;
        juce::File file;
        EchoMatrixPresets::Category category = EchoMatrixPresets::Category::uncategorised;
    };

    /** A complete patch captured from a preset, used as a morph endpoint. */
    struct MorphEndpoint
    {
        bool valid = false;
        juce::String label;
        EchoMatrixPatch::ParamMap values;
        std::array<EchoMatrixSync::State, 6> sync {};
        PresetEntry entry;
    };

    int selectedCategoryFilter() const
    {
        const int id = categoryBox.getSelectedId();
        if (id <= 1)
            return -1;

        if (id == 7)
            return (int) EchoMatrixPresets::Category::uncategorised;

        return juce::jlimit (0, 4, id - 2);
    }

    static bool isSamePreset (const PresetEntry& a, const PresetEntry& b)
    {
        if (a.kind != b.kind)
            return false;

        if (a.kind == PresetEntry::Kind::init)
            return true;

        if (a.kind == PresetEntry::Kind::factory)
            return a.factoryIndex == b.factoryIndex;

        return a.file == b.file;
    }

    static juce::String presetListName (const PresetEntry& entry)
    {
        // Top-bar list marker. Display-only: entry.name stays the real name.
        return entry.kind == PresetEntry::Kind::user ? entry.name + " *" : entry.name;
    }

    std::vector<PresetEntry> buildUserPresetEntries()
    {
        juce::Array<juce::File> files;
        presetDirectory.findChildFiles (files, juce::File::findFiles, true, "*.echomatrix.xml");
        files.sort();

        std::vector<PresetEntry> userEntries;
        for (const auto& file : files)
        {
            juce::String name;
            EchoMatrixPresets::Category category = EchoMatrixPresets::Category::uncategorised;
            EchoMatrixPresets::readFileHeader (file, name, category);
            userEntries.push_back ({ name, PresetEntry::Kind::user, -1, file, category });
        }

        std::sort (userEntries.begin(), userEntries.end(),
                   [] (const PresetEntry& a, const PresetEntry& b)
                   {
                       const int orderA = EchoMatrixPresets::sortOrder (a.category);
                       const int orderB = EchoMatrixPresets::sortOrder (b.category);
                       if (orderA != orderB)
                           return orderA < orderB;

                       return a.name.compareIgnoreCase (b.name) < 0;
                   });

        return userEntries;
    }

    /** Top-bar list: factory and user presets merged in name order. */
    std::vector<PresetEntry> buildAllPresetEntries()
    {
        std::vector<PresetEntry> allEntries;

        for (int i = 0; i < (int) factoryPresets.size(); ++i)
            allEntries.push_back ({ factoryPresets[(size_t) i].name,
                                    PresetEntry::Kind::factory, i, {},
                                    factoryPresets[(size_t) i].category });

        const auto userEntries = buildUserPresetEntries();
        allEntries.insert (allEntries.end(), userEntries.begin(), userEntries.end());

        std::sort (allEntries.begin(), allEntries.end(),
                   [] (const PresetEntry& a, const PresetEntry& b)
                   {
                       const int orderA = EchoMatrixPresets::sortOrder (a.category);
                       const int orderB = EchoMatrixPresets::sortOrder (b.category);
                       if (orderA != orderB)
                           return orderA < orderB;

                       const int byName = a.name.compareIgnoreCase (b.name);
                       if (byName != 0)
                           return byName < 0;

                       // Same name: list the factory preset first.
                       return a.kind == PresetEntry::Kind::factory
                           && b.kind != PresetEntry::Kind::factory;
                   });

        allEntries.insert (allEntries.begin(),
                           PresetEntry { "Init", PresetEntry::Kind::init, -1, {},
                                         EchoMatrixPresets::Category::uncategorised });
        return allEntries;
    }

    /** Morph combos: plain catalog, factory block then user block, no marker. */
    std::vector<PresetEntry> buildMorphPresetEntries()
    {
        std::vector<PresetEntry> entries;

        for (int i = 0; i < (int) factoryPresets.size(); ++i)
            entries.push_back ({ factoryPresets[(size_t) i].name,
                                 PresetEntry::Kind::factory, i, {},
                                 factoryPresets[(size_t) i].category });

        const auto userEntries = buildUserPresetEntries();
        entries.insert (entries.end(), userEntries.begin(), userEntries.end());

        entries.insert (entries.begin(),
                        PresetEntry { "Init", PresetEntry::Kind::init, -1, {},
                                      EchoMatrixPresets::Category::uncategorised });
        return entries;
    }

    void refreshPresetList (int selectIndex = -1)
    {
        PresetEntry previousEntry;
        bool hasPrevious = false;

        if (presetBox.getSelectedId() > 0)
        {
            const int previousIndex = presetBox.getSelectedId() - 1;
            if (previousIndex >= 0 && previousIndex < (int) presetEntries.size())
            {
                previousEntry = presetEntries[(size_t) previousIndex];
                hasPrevious = true;
            }
        }

        const int filter = selectedCategoryFilter();

        const auto allEntries = buildAllPresetEntries();

        presetEntries.clear();
        for (const auto& entry : allEntries)
        {
            if (entry.kind != PresetEntry::Kind::init
                && filter >= 0
                && (int) entry.category != filter)
                continue;

            presetEntries.push_back (entry);
        }

        updatingPresetList = true;
        presetBox.clear (juce::dontSendNotification);

        EchoMatrixPresets::Category lastCategory = EchoMatrixPresets::Category::uncategorised;
        bool haveCategory = false;
        int nextId = 1;

        for (const auto& entry : presetEntries)
        {
            if (entry.kind != PresetEntry::Kind::init)
            {
                if (! haveCategory || entry.category != lastCategory)
                {
                    presetBox.addSectionHeading (EchoMatrixPresets::displayName (entry.category));
                    lastCategory = entry.category;
                    haveCategory = true;
                }
            }

            presetBox.addItem (presetListName (entry), nextId++);
        }

        int indexToSelect = -1;

        if (selectIndex >= 0)
        {
            indexToSelect = selectIndex;
        }
        else if (hasPrevious)
        {
            for (int i = 0; i < (int) presetEntries.size(); ++i)
            {
                if (isSamePreset (presetEntries[(size_t) i], previousEntry))
                {
                    indexToSelect = i;
                    break;
                }
            }
        }

        if (indexToSelect >= 0 && indexToSelect < (int) presetEntries.size())
            presetBox.setSelectedId (indexToSelect + 1, juce::dontSendNotification);
        else
            presetBox.setText ("Select preset...", juce::dontSendNotification);

        updatingPresetList = false;
        refreshMorphList();
    }

    void loadSelectedPreset (bool addUndo = true)
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index < 0 || index >= (int) presetEntries.size())
            return;

        if (morphActive)
            setMorphMode (false);

        loadPresetEntry (presetEntries[(size_t) index], addUndo);
    }

    void loadPresetEntry (const PresetEntry& entry, bool addUndo)
    {
        if (addUndo)
            pushUndo();

        setPresetNameText (entry.name);
        selectNone();
        if (cloud != nullptr)
            cloud->resetView();

        if (entry.kind == PresetEntry::Kind::init)
        {
            processor.setDelaySyncStates ({});
            resetAll();
            statusLabel.setText ("Loaded basic stereo delay", juce::dontSendNotification);
            return;
        }

        if (entry.kind == PresetEntry::Kind::factory)
        {
            if (entry.factoryIndex >= 0 && entry.factoryIndex < (int) factoryPresets.size())
            {
                const auto& factory = factoryPresets[(size_t) entry.factoryIndex];
                processor.setDelaySyncStates (factory.sync);
                applyPresetValues (factory.values, true);
                processor.applyDelaySyncIfNeeded (true);
                statusLabel.setText ("Loaded factory preset: " + entry.name,
                                     juce::dontSendNotification);
            }
            return;
        }

        juce::XmlDocument document (entry.file);
        auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixPreset");
        if (xml == nullptr)
        {
            statusLabel.setText ("Could not load preset: " + entry.file.getFileName(),
                                 juce::dontSendNotification);
            return;
        }

        EchoMatrixPresets::ParsedPreset parsed;
        if (! EchoMatrixPresets::parseElement (*xml, parsed))
        {
            statusLabel.setText ("Could not read preset: " + entry.file.getFileName(),
                                 juce::dontSendNotification);
            return;
        }

        processor.setDelaySyncStates (parsed.sync);
        applyPresetValues (parsed.values, true);
        processor.applyDelaySyncIfNeeded (true);
        statusLabel.setText ("Loaded preset: " + entry.name, juce::dontSendNotification);
    }

    void applyPresetValues (const std::map<juce::String, float>& values, bool resetFirst)
    {
        if (resetFirst && processor.fDSP != nullptr)
            processor.fDSP->instanceResetUserInterface();

        auto& map = processor.fStateUI.getMap();
        for (const auto& value : values)
        {
            const auto it = map.find (value.first.toStdString());
            if (it != map.end())
                *it->second = (FAUSTFLOAT) value.second;
        }

        processor.fParameterUI.updateAllZones();
        refreshAll();
    }

    //==========================================================================
    // Preset morphing: two complete patches blended by one control.

    EchoMatrixPatch::ParamMap faustDefaultValues() const
    {
        EchoMatrixPatch::ParamMap defaults;

        for (auto* parameter : processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                defaults[ranged->getParameterID()] = ranged->convertFrom0to1 (ranged->getDefaultValue());

        return defaults;
    }

    bool resolvePresetEntry (const PresetEntry& entry,
                             EchoMatrixPatch::ParamMap& values,
                             std::array<EchoMatrixSync::State, 6>& sync) const
    {
        values = faustDefaultValues();
        sync = {};

        if (values.empty())
            return false;

        if (entry.kind == PresetEntry::Kind::init)
        {
            for (const auto& item : EchoMatrixPatch::basicStereoDelay())
                values[item.first] = item.second;

            return true;
        }

        if (entry.kind == PresetEntry::Kind::factory)
        {
            if (entry.factoryIndex < 0 || entry.factoryIndex >= (int) factoryPresets.size())
                return false;

            const auto& factory = factoryPresets[(size_t) entry.factoryIndex];

            for (const auto& item : factory.values)
                values[item.first] = item.second;

            sync = factory.sync;
            return true;
        }

        if (! entry.file.existsAsFile())
            return false;

        juce::XmlDocument document (entry.file);
        auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixPreset");
        if (xml == nullptr)
            return false;

        EchoMatrixPresets::ParsedPreset parsed;
        if (! EchoMatrixPresets::parseElement (*xml, parsed))
            return false;

        for (const auto& item : parsed.values)
            values[item.first] = item.second;

        sync = parsed.sync;
        return true;
    }

    void applyMorph (double amount01)
    {
        morphApplyPending = false;

        if (! (morphA.valid && morphB.valid))
            return;

        const float t = (float) juce::jlimit (0.0, 1.0, amount01);

        auto blended = morphA.values;

        for (const auto& item : morphB.values)
        {
            const auto it = blended.find (item.first);
            const float a = it != blended.end() ? it->second : item.second;
            blended[item.first] = a + (item.second - a) * t;
        }

        // Sync settings cannot interpolate: take the nearest endpoint.
        processor.setDelaySyncStates (t < 0.5f ? morphA.sync : morphB.sync);
        applyPresetValues (blended, false);
        processor.applyDelaySyncIfNeeded (true);

        if (t > 0.0005f)
        {
            const auto name = morphA.label + " x " + morphB.label;

            if (presetNameEditor.getText().trim() != name)
            {
                setPresetNameText (name);
                clearPresetSelection();
            }
        }

        const int bPercent = (int) std::lround (100.0 * t);
        statusLabel.setText ("Morph: " + juce::String (100 - bPercent) + "% A / "
                                 + juce::String (bPercent) + "% B",
                             juce::dontSendNotification);

        refreshMorphControls();
    }

    void flushPendingMorph()
    {
        if (! morphApplyPending)
            return;

        morphApplyPending = false;

        if (morphActive && morphA.valid && morphB.valid)
            applyMorph (morphAmount.getValue() / 100.0);
    }

    int findMorphEntryIndex (const PresetEntry& entry) const
    {
        for (int i = 0; i < (int) morphEntries.size(); ++i)
            if (isSamePreset (morphEntries[(size_t) i], entry))
                return i;

        return -1;
    }

    void syncMorphComboSelections()
    {
        updatingMorphControls = true;

        const int aIndex = morphA.valid ? findMorphEntryIndex (morphA.entry) : -1;
        const int bIndex = morphB.valid ? findMorphEntryIndex (morphB.entry) : -1;

        morphACombo.setSelectedId (aIndex >= 0 ? aIndex + 1 : 0, juce::dontSendNotification);
        morphBCombo.setSelectedId (bIndex >= 0 ? bIndex + 1 : 0, juce::dontSendNotification);

        updatingMorphControls = false;
    }

    void refreshMorphList()
    {
        morphEntries = buildMorphPresetEntries();

        updatingMorphControls = true;

        for (auto* box : { &morphACombo, &morphBCombo })
        {
            box->clear (juce::dontSendNotification);

            EchoMatrixPresets::Category lastCategory = EchoMatrixPresets::Category::uncategorised;
            bool haveCategory = false;
            int nextId = 1;

            for (const auto& entry : morphEntries)
            {
                if (entry.kind != PresetEntry::Kind::init)
                {
                    if (! haveCategory || entry.category != lastCategory)
                    {
                        box->addSectionHeading (EchoMatrixPresets::displayName (entry.category));
                        lastCategory = entry.category;
                        haveCategory = true;
                    }
                }

                box->addItem (entry.name, nextId++);
            }
        }

        updatingMorphControls = false;

        if (morphA.valid)
        {
            const int index = findMorphEntryIndex (morphA.entry);

            if (index < 0)
                morphA = {};
            else
            {
                morphA.entry = morphEntries[(size_t) index];
                morphA.label = morphA.entry.name;
            }
        }

        if (morphB.valid)
        {
            const int index = findMorphEntryIndex (morphB.entry);

            if (index < 0)
                morphB = {};
            else
            {
                morphB.entry = morphEntries[(size_t) index];
                morphB.label = morphB.entry.name;
            }
        }

        syncMorphComboSelections();
        refreshMorphControls();
    }

    void updateMorphEnablement()
    {
        morphACombo.setEnabled (morphActive);
        morphBCombo.setEnabled (morphActive && morphA.valid);
        morphAmount.setEnabled (morphActive && morphA.valid && morphB.valid);
        morphSwapButton.setEnabled (morphActive && morphA.valid && morphB.valid);
    }

    void refreshMorphControls()
    {
        const double t = morphAmount.getValue() / 100.0;
        const int aPercent = (int) std::lround (100.0 * (1.0 - t));
        const int bPercent = (int) std::lround (100.0 * t);

        morphInfo.setText ("A: " + (morphA.valid ? morphA.label : juce::String ("not set"))
                               + "\nB: " + (morphB.valid ? morphB.label : juce::String ("not set"))
                               + "\nA " + juce::String (aPercent) + "%  /  B "
                               + juce::String (bPercent) + "%",
                           juce::dontSendNotification);

        updateMorphEnablement();
    }

    void updateMorphVisibility()
    {
        const bool m = morphActive;

        morphACombo.setVisible (m);
        morphBCombo.setVisible (m);
        morphALabel.setVisible (m);
        morphBLabel.setVisible (m);
        morphAmount.setVisible (m);
        morphInfo.setVisible (m);
        morphSwapButton.setVisible (m);

        highlightLabel.setVisible (! m);
        highlightInputsButton.setVisible (! m);
        highlightOutputsButton.setVisible (! m);

        if (m)
        {
            dtKnob.setVisible (false);
            mfKnob.setVisible (false);
            mdKnob.setVisible (false);
            mwKnob.setVisible (false);
            edgeKnob.setVisible (false);
            syncButton.setVisible (false);
            divisionBox.setVisible (false);
            bpmLabel.setVisible (false);
            syncInfo.setVisible (false);
            resetNodeButton.setVisible (false);
        }
    }

    void clearMorphEndpoints()
    {
        morphA = {};
        morphB = {};
        morphApplyPending = false;

        updatingMorphControls = true;
        morphACombo.setSelectedId (0, juce::dontSendNotification);
        morphBCombo.setSelectedId (0, juce::dontSendNotification);
        morphAmount.setValue (0.0, juce::dontSendNotification);
        updatingMorphControls = false;

        refreshMorphControls();
    }

    void setMorphMode (bool shouldBeActive)
    {
        if (morphActive == shouldBeActive)
            return;

        morphActive = shouldBeActive;
        morphButton.setToggleState (shouldBeActive, juce::dontSendNotification);

        if (morphActive)
        {
            clearMorphEndpoints();
            selectNone();
            inspectorTitle.setText ("Preset Morph", juce::dontSendNotification);
            inspectorInfo.setText ("Pick Preset A, then Preset B.\n"
                                   "Morphed values stay live when this panel closes.",
                                   juce::dontSendNotification);
        }
        else
        {
            morphA = {};
            morphB = {};
            morphApplyPending = false;

            updatingMorphControls = true;
            morphAmount.setValue (0.0, juce::dontSendNotification);
            updatingMorphControls = false;

            // Rebuild the normal inspector for the current selection.
            if (selectedNode >= 0)
                selectNode (selectedNode);
            else if (selectedSource >= 0)
                selectEdge (selectedSource, selectedDestination);
            else
                selectNone();
        }

        updateMorphVisibility();
        refreshMorphControls();
        resized();
    }

    void onMorphEndpointChanged (bool isA)
    {
        if (updatingMorphControls || ! morphActive)
            return;

        auto& combo = isA ? morphACombo : morphBCombo;
        auto& endpoint = isA ? morphA : morphB;

        const int index = combo.getSelectedId() - 1;

        if (index < 0 || index >= (int) morphEntries.size())
        {
            endpoint = {};
            refreshMorphControls();
            return;
        }

        const auto entry = morphEntries[(size_t) index];

        if (isA)
        {
            if (entry.kind == PresetEntry::Kind::user && ! entry.file.existsAsFile())
            {
                endpoint = {};
                refreshMorphControls();
                statusLabel.setText ("Could not read preset: " + entry.name,
                                     juce::dontSendNotification);
                return;
            }

            endpoint = {};
            loadPresetEntry (entry, true);

            endpoint.valid = true;
            endpoint.label = entry.name;
            endpoint.entry = entry;
            endpoint.values = currentValues();
            endpoint.sync = processor.getDelaySyncStates();

            // The morph panel drives the patch now, not the preset bar.
            clearPresetSelection();
        }
        else
        {
            EchoMatrixPatch::ParamMap values;
            std::array<EchoMatrixSync::State, 6> sync {};

            if (! resolvePresetEntry (entry, values, sync))
            {
                endpoint = {};
                refreshMorphControls();
                statusLabel.setText ("Could not read preset: " + entry.name,
                                     juce::dontSendNotification);
                return;
            }

            endpoint.valid = true;
            endpoint.label = entry.name;
            endpoint.entry = entry;
            endpoint.values = std::move (values);
            endpoint.sync = sync;
        }

        morphApplyPending = false;
        refreshMorphControls();

        if (morphA.valid && morphB.valid && morphAmount.getValue() > 0.0001)
        {
            pushUndo();
            applyMorph (morphAmount.getValue() / 100.0);
        }
    }

    void swapMorphEndpoints()
    {
        if (! (morphA.valid && morphB.valid))
            return;

        pushUndo();

        std::swap (morphA.values, morphB.values);
        std::swap (morphA.sync, morphB.sync);
        std::swap (morphA.label, morphB.label);
        std::swap (morphA.entry, morphB.entry);

        const double newAmount = 100.0 - morphAmount.getValue();

        updatingMorphControls = true;
        morphAmount.setValue (newAmount, juce::dontSendNotification);
        updatingMorphControls = false;

        syncMorphComboSelections();
        applyMorph (newAmount / 100.0);
    }

    juce::String sanitisePresetName (juce::String name) const
    {
        if (name.trim().isEmpty())
            name = "User Preset";

        juce::String safe;
        for (int i = 0; i < name.length(); ++i)
        {
            const auto c = name[i];
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
                || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_')
                safe += c;
        }

        safe = safe.trim().replaceCharacter (' ', '_');
        return safe.isEmpty() ? "User_Preset" : safe;
    }

    static int categoryComboId (EchoMatrixPresets::Category category)
    {
        return 2 + (int) category;
    }

    void savePreset()
    {
        EchoMatrixPresets::Category initialCategory = EchoMatrixPresets::Category::delay;

        const int filter = selectedCategoryFilter();
        if (filter >= 0 && filter <= 4)
        {
            initialCategory = (EchoMatrixPresets::Category) filter;
        }
        else
        {
            const int selectedIndex = presetBox.getSelectedId() - 1;
            if (selectedIndex >= 0 && selectedIndex < (int) presetEntries.size())
            {
                const auto category = presetEntries[(size_t) selectedIndex].category;
                if (EchoMatrixPresets::isFactoryCategory (category))
                    initialCategory = category;
            }
        }

        auto initialName = presetNameEditor.getText().trim();
        if (initialName.isEmpty())
            initialName = "User Preset";

        juce::Component::SafePointer<EchoMatrixCustomEditor> safe (this);

        auto* content = new EchoMatrixSavePresetDialog (
            initialName, initialCategory,
            [safe] (bool saved, const juce::String& name, EchoMatrixPresets::Category category)
            {
                if (saved && safe.getComponent() != nullptr)
                    safe->savePresetToCategory (category, name);
            });

        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned (content);
        options.dialogTitle = "Save Preset";
        options.dialogBackgroundColour = juce::Colour (0xff0d1117);
        options.componentToCentreAround = this;
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = false;

        options.launchAsync();
    }

    void savePresetToCategory (EchoMatrixPresets::Category category,
                               const juce::String& requestedName)
    {
        if (! EchoMatrixPresets::isFactoryCategory (category))
            category = EchoMatrixPresets::Category::delay;

        const auto displayName = requestedName.trim().isEmpty()
                               ? juce::String ("User Preset")
                               : requestedName.trim();
        const auto safeName = sanitisePresetName (displayName);
        const auto folder = presetDirectory.getChildFile (EchoMatrixPresets::folderName (category));

        if (! folder.exists() && ! folder.createDirectory().wasOk())
        {
            statusLabel.setText ("Could not create preset folder", juce::dontSendNotification);
            return;
        }

        const auto file = folder.getChildFile (safeName + ".echomatrix.xml");

        juce::XmlElement root ("EchoMatrixPreset");
        root.setAttribute ("name", displayName);
        root.setAttribute ("version", 2);
        root.setAttribute ("category", EchoMatrixPresets::displayName (category));
        if (lastRandomSeed != 0)
            root.setAttribute ("seed", juce::String (lastRandomSeed));

        for (const auto& item : processor.fStateUI.getMap())
        {
            auto* param = root.createNewChildElement ("PARAM");
            param->setAttribute ("id", juce::String (item.first));
            param->setAttribute ("value", (double) *item.second);
        }

        const auto syncStates = processor.getDelaySyncStates();
        for (int unit = 0; unit < 6; ++unit)
        {
            auto* sync = root.createNewChildElement ("SYNC");
            sync->setAttribute ("unit", unit);
            sync->setAttribute ("enabled", syncStates[(size_t) unit].enabled ? 1 : 0);
            sync->setAttribute ("division", syncStates[(size_t) unit].division);
        }

        if (! root.writeTo (file))
        {
            statusLabel.setText ("Could not write preset file", juce::dontSendNotification);
            return;
        }

        const int currentFilter = selectedCategoryFilter();
        if (currentFilter >= 0 && currentFilter != (int) category)
            categoryBox.setSelectedId (categoryComboId (category), juce::dontSendNotification);

        int newIndex = -1;
        refreshPresetList();
        for (int i = 0; i < (int) presetEntries.size(); ++i)
        {
            if (presetEntries[(size_t) i].kind == PresetEntry::Kind::user
                && presetEntries[(size_t) i].file == file)
            {
                newIndex = i;
                break;
            }
        }

        refreshPresetList (newIndex);
        setPresetNameText (displayName);
        statusLabel.setText ("Saved " + EchoMatrixPresets::displayName (category)
                                 + " preset: " + displayName,
                             juce::dontSendNotification);
    }

    void deletePreset()
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index < 0 || index >= (int) presetEntries.size())
            return;

        const auto& entry = presetEntries[(size_t) index];
        if (entry.kind != PresetEntry::Kind::user)
        {
            statusLabel.setText ("Factory presets cannot be deleted", juce::dontSendNotification);
            return;
        }

        if (entry.file.deleteFile())
        {
            statusLabel.setText ("Deleted preset: " + entry.name, juce::dontSendNotification);
            refreshPresetList (0);
        }
        else
        {
            statusLabel.setText ("Could not delete preset", juce::dontSendNotification);
        }
    }

    FaustPlugInAudioProcessor& processor;

    juce::Label presetLabel;
    juce::Label categoryLabel;
    juce::ComboBox categoryBox;
    juce::ComboBox presetBox;
    juce::TextEditor presetNameEditor;
    juce::TextButton saveButton { "Save" };
    juce::TextButton deleteButton { "Delete" };
    juce::TextButton initButton { "Init" };
    juce::ToggleButton showZeroButton;
    juce::TextButton resetViewButton { "Reset View" };
    juce::Label statusLabel;

    juce::TextButton templatesButton { "Templates" };
    juce::TextButton randomButton { "Random" };
    juce::TextButton copyButton { "Copy" };
    juce::TextButton pasteButton { "Paste" };
    juce::TextButton addTapButton { "Add Tap" };
    juce::TextButton undoButton { "Undo" };
    juce::ToggleButton lockTimesButton { "Times" };
    juce::ToggleButton lockRoutingButton { "Route" };
    juce::ToggleButton lockModButton { "Mod" };

    juce::TabbedComponent tabs;
    EchoMatrixCloudView* cloud = nullptr;
    EchoMatrixMatrixGrid* grid = nullptr;

    juce::Label inspectorTitle;
    juce::Label inspectorInfo;
    juce::Label highlightLabel;
    juce::ToggleButton highlightInputsButton { "Inputs" };
    juce::ToggleButton highlightOutputsButton { "Outputs" };
    EchoMatrixParamKnob dtKnob;
    EchoMatrixParamKnob mfKnob;
    EchoMatrixParamKnob mdKnob;
    EchoMatrixParamKnob mwKnob;
    EchoMatrixParamKnob edgeKnob;
    EchoMatrixParamKnob outputKnob;
    EchoMatrixParamKnob mixKnob;
    juce::TextButton resetNodeButton { "Reset" };

    juce::ToggleButton syncButton { "Sync" };
    juce::ComboBox divisionBox;
    juce::Label bpmLabel;
    juce::Label syncInfo;
    bool updatingSyncControls = false;

    int selectedNode = -1;
    int selectedSource = -1;
    int selectedDestination = -1;
    bool updatingPresetList = false;

    std::vector<PatchState> undoStack;

    juce::File presetDirectory;
    std::vector<FactoryPreset> factoryPresets;
    std::vector<PresetEntry> presetEntries;

    juce::ToggleButton morphButton { "Morph" };
    juce::ComboBox morphACombo;
    juce::ComboBox morphBCombo;
    juce::Label morphALabel;
    juce::Label morphBLabel;
    juce::Label morphInfo;
    juce::Slider morphAmount;
    juce::TextButton morphSwapButton { "Swap A/B" };

    bool morphActive = false;
    bool updatingMorphControls = false;
    bool morphApplyPending = false;
    MorphEndpoint morphA;
    MorphEndpoint morphB;
    std::vector<PresetEntry> morphEntries;
};
