#pragma once

/*
    EchoMatrix custom editor.

    This file is included by the generated FaustPluginProcessor.cpp after the
    FaustPlugInAudioProcessor class has been declared. It deliberately keeps
    the DSP and host-parameter layer untouched and only replaces the editor.

    Design notes: docs/3d-gui-concept.md
*/

#include "JuceLibraryCode/JuceHeader.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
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

    inline juce::String displayUnit (int unit)
    {
        if (unit == 6) return "L";
        if (unit == 7) return "R";
        return "U" + juce::String (unit);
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
                auto* s = new juce::Slider();
                sliders.add (s);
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
    juce::OwnedArray<juce::Slider> sliders;
};

//==============================================================================
/** Rotatable 2.5D delay cloud. */
class EchoMatrixCloudView : public juce::Component
{
public:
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
    std::function<void()> onSelectNone;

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
        distanceGoal = 720.0f;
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

        const int node = nodeAt (e.position);
        if (node >= 0)
        {
            selectedNode = node;
            selectedSource = selectedDestination = -1;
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

        setMouseCursor ((hoverNode >= 0 || hoverEdge) ? juce::MouseCursor::PointingHandCursor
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
            result.ringRadius = screenRadius (source, node) + 13.0f;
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
        if (geometry.selfLoop)
        {
            const float angle = -0.72f * juce::MathConstants<float>::halfPi;
            const auto point = geometry.centre + juce::Point<float> (
                std::cos (angle) * geometry.ringRadius,
                std::sin (angle) * geometry.ringRadius);
            const auto tangent = juce::Point<float> (-std::sin (angle), std::cos (angle));
            drawArrow (g, point, tangent, arrowColour, arrowSize);
        }
        else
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
    float distance = 720.0f;
    Vec3 camTarget;
    Vec3 camTargetGoal;
    float distanceGoal = 720.0f;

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
    juce::Point<float> dragStart;
    juce::Point<float> dragStartMouse;
    juce::Point<float> lastMouse;
    juce::Point<float> mousePos;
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
        setSize (1180, 760);
        setResizable (true, true);
        setResizeLimits (1000, 680, 1600, 1100);

        presetLabel.setText ("Preset", juce::dontSendNotification);
        presetLabel.setJustificationType (juce::Justification::centredLeft);
        presetLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
        presetLabel.setFont (juce::Font (13.0f, juce::Font::bold));
        addAndMakeVisible (presetLabel);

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

        presetNameEditor.setTextToShowWhenEmpty ("Preset name", juce::Colour (0xff7a8797));
        presetNameEditor.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff111827));
        presetNameEditor.setColour (juce::TextEditor::textColourId, juce::Colours::white);
        presetNameEditor.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff3a4a5e));
        presetNameEditor.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xff35d0c0));
        presetNameEditor.onReturnKey = [this] { savePreset(); };
        addAndMakeVisible (presetNameEditor);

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
        cloud->onSelectNone = [this] { selectNone(); };
        tabs.addTab ("Cloud", juce::Colour (0xff1b2430), cloud, true);

        grid = new EchoMatrixMatrixGrid (
            [this] (const juce::String& id) { return (float) getParam (id); },
            [this] (const juce::String& id, float value) { setParam (id, value); });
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
                          0.0, 1.5, 0.01, "", 0.0, paramCallback);

        addAndMakeVisible (dtKnob);
        addAndMakeVisible (mfKnob);
        addAndMakeVisible (mdKnob);
        addAndMakeVisible (mwKnob);
        addAndMakeVisible (edgeKnob);
        addAndMakeVisible (outputKnob);

        styleButton (resetNodeButton);
        resetNodeButton.onClick = [this] { resetSelection(); };
        addAndMakeVisible (resetNodeButton);

        buildFactoryPresets();
        presetDirectory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("EchoMatrix")
                              .getChildFile ("Presets");
        presetDirectory.createDirectory();

        refreshPresetList (-1);
        selectNone();
        cloud->refreshModel();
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

        const int inspectorX = getWidth() - 292;
        g.setColour (juce::Colour (0xff1b2430));
        g.fillRect (inspectorX, 52, 1, getHeight() - 52);
    }

    void resized() override
    {
        auto top = getLocalBounds().removeFromTop (52);

        presetLabel.setBounds (top.removeFromLeft (58).reduced (5, 12));
        presetBox.setBounds (top.removeFromLeft (228).reduced (4, 9));
        presetNameEditor.setBounds (top.removeFromLeft (182).reduced (4, 9));
        saveButton.setBounds (top.removeFromLeft (66).reduced (4, 9));
        deleteButton.setBounds (top.removeFromLeft (72).reduced (4, 9));
        initButton.setBounds (top.removeFromLeft (56).reduced (4, 9));
        showZeroButton.setBounds (top.removeFromLeft (92).reduced (4, 9));
        resetViewButton.setBounds (top.removeFromLeft (96).reduced (4, 9));
        statusLabel.setBounds (top.reduced (6, 9));

        const int inspectorWidth = 292;
        const int tabsWidth = juce::jmax (100, getWidth() - inspectorWidth - 20);
        tabs.setBounds (10, 58, tabsWidth, juce::jmax (100, getHeight() - 68));

        const int ix = getWidth() - inspectorWidth + 8;
        const int iw = inspectorWidth - 16;

        inspectorTitle.setBounds (ix, 62, iw, 26);
        inspectorInfo.setBounds (ix, 90, iw, 52);

        highlightLabel.setBounds (ix, 146, 64, 24);
        highlightInputsButton.setBounds (ix + 64, 146, 82, 24);
        highlightOutputsButton.setBounds (ix + 148, 146, 92, 24);

        const int knobWidth = (iw - 8) / 2;
        const int knobHeight = 110;
        dtKnob.setBounds (ix, 176, knobWidth, knobHeight);
        mfKnob.setBounds (ix + knobWidth + 8, 176, knobWidth, knobHeight);
        mdKnob.setBounds (ix, 290, knobWidth, knobHeight);
        mwKnob.setBounds (ix + knobWidth + 8, 290, knobWidth, knobHeight);

        edgeKnob.setBounds (ix + 20, 188, iw - 40, 128);
        outputKnob.setBounds (ix + 20, getHeight() - 168, iw - 40, 112);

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
    }

    void selectNone()
    {
        selectedNode = -1;
        selectedSource = selectedDestination = -1;
        if (cloud != nullptr)
            cloud->setSelection (-1, -1, -1);

        dtKnob.setVisible (false);
        mfKnob.setVisible (false);
        mdKnob.setVisible (false);
        mwKnob.setVisible (false);
        edgeKnob.setVisible (false);
        resetNodeButton.setVisible (false);

        inspectorTitle.setText ("EchoMatrix", juce::dontSendNotification);
        inspectorInfo.setText ("Select a delay or connection to edit it.\n"
                              "Drag the background to rotate, scroll to zoom.",
                              juce::dontSendNotification);
        refreshInspectorValues();
    }

    void selectNode (int node)
    {
        selectedNode = node;
        selectedSource = selectedDestination = -1;
        if (cloud != nullptr)
            cloud->setSelection (node, -1, -1);

        const bool delay = node >= 0 && node < 6;
        dtKnob.setVisible (delay);
        mfKnob.setVisible (delay);
        mdKnob.setVisible (delay);
        mwKnob.setVisible (delay);
        edgeKnob.setVisible (false);
        resetNodeButton.setVisible (node >= 0);

        if (delay)
        {
            dtKnob.setParamId (EchoMatrixIds::delay (node, "Delay_Time", "DT"));
            mfKnob.setParamId (EchoMatrixIds::delay (node, "ModFreq", "MF"));
            mdKnob.setParamId (EchoMatrixIds::delay (node, "ModDepth", "MD"));
            mwKnob.setParamId (EchoMatrixIds::delay (node, "ModWave", "MW"));
        }

        inspectorTitle.setText (delay ? "Delay U" + juce::String (node)
                                      : (node == 6 ? "L - Left Port" : "R - Right Port"),
                                 juce::dontSendNotification);
        refreshInspectorValues();
    }

    void selectEdge (int source, int destination)
    {
        selectedNode = -1;
        selectedSource = source;
        selectedDestination = destination;
        if (cloud != nullptr)
            cloud->setSelection (-1, source, destination);

        dtKnob.setVisible (false);
        mfKnob.setVisible (false);
        mdKnob.setVisible (false);
        mwKnob.setVisible (false);
        edgeKnob.setVisible (true);
        resetNodeButton.setVisible (true);

        edgeKnob.setParamId (EchoMatrixIds::matrix (source, destination));
        edgeKnob.setTitleText (EchoMatrixIds::displayUnit (source)
                               + " to " + EchoMatrixIds::displayUnit (destination));
        inspectorTitle.setText ("Connection", juce::dontSendNotification);
        refreshInspectorValues();
    }

    void refreshInspectorValues()
    {
        outputKnob.refresh (getParam (EchoMatrixIds::outputGain()));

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

    void resetSelection()
    {
        if (selectedNode >= 0 && selectedNode < 6)
        {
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
        if (processor.fDSP != nullptr)
            processor.fDSP->instanceResetUserInterface();

        processor.fParameterUI.updateAllZones();
        refreshAll();
    }

    void loadInit()
    {
        resetAll();
        selectNone();
        if (cloud != nullptr)
            cloud->resetView();
        presetBox.setSelectedId (1, juce::dontSendNotification);
        presetNameEditor.setText ({}, juce::dontSendNotification);
        statusLabel.setText ("Initialized", juce::dontSendNotification);
    }

    struct FactoryPreset
    {
        juce::String name;
        std::map<juce::String, float> values;
    };

    void buildFactoryPresets()
    {
        factoryPresets.clear();

        auto add = [this] (const juce::String& name,
                           std::initializer_list<std::pair<juce::String, float>> values)
        {
            FactoryPreset preset;
            preset.name = name;
            for (const auto& value : values)
                preset.values[value.first] = value.second;
            factoryPresets.push_back (preset);
        };

        const auto dt = [] (int i) { return EchoMatrixIds::delay (i, "Delay_Time", "DT"); };
        const auto mf = [] (int i) { return EchoMatrixIds::delay (i, "ModFreq", "MF"); };
        const auto md = [] (int i) { return EchoMatrixIds::delay (i, "ModDepth", "MD"); };
        const auto mx = [] (int s, int d) { return EchoMatrixIds::matrix (s, d); };

        add ("Simple Stereo Delay", {
            { dt (0), 250.0f }, { dt (1), 250.0f },
            { mx (6, 0), 1.0f }, { mx (7, 1), 1.0f },
            { mx (0, 0), 0.5f }, { mx (1, 1), 0.5f },
            { mx (0, 6), 0.75f }, { mx (1, 7), 0.75f },
            { mx (6, 6), 0.75f }, { mx (7, 7), 0.75f }
        });

        add ("Ping Pong Delay", {
            { dt (0), 250.0f }, { dt (1), 250.0f },
            { mx (6, 0), 1.0f }, { mx (7, 1), 1.0f },
            { mx (0, 1), 0.5f }, { mx (1, 0), 0.5f },
            { mx (0, 6), 0.75f }, { mx (1, 7), 0.75f },
            { mx (6, 6), 0.75f }, { mx (7, 7), 0.75f }
        });

        add ("Chorus Into Delay", {
            { dt (0), 25.0f }, { dt (1), 25.0f },
            { dt (2), 250.0f }, { dt (3), 250.0f },
            { mf (0), 0.4f }, { mf (1), 0.5f },
            { md (0), 0.2f }, { md (1), 0.2f },
            { mx (6, 0), 1.0f }, { mx (7, 1), 1.0f },
            { mx (0, 0), 0.5f }, { mx (1, 1), 0.5f },
            { mx (0, 2), 1.0f }, { mx (1, 3), 1.0f },
            { mx (2, 2), 0.5f }, { mx (3, 3), 0.5f },
            { mx (0, 6), 0.75f }, { mx (1, 7), 0.75f },
            { mx (2, 6), 0.75f }, { mx (3, 7), 0.75f },
            { mx (6, 6), 0.75f }, { mx (7, 7), 0.75f }
        });
    }

    struct PresetEntry
    {
        enum class Kind { init, factory, user };

        juce::String name;
        Kind kind = Kind::init;
        int factoryIndex = -1;
        juce::File file;
    };

    juce::String readPresetName (const juce::File& file) const
    {
        juce::XmlDocument document (file);
        if (auto xml = document.getDocumentElementIfTagMatches ("EchoMatrixPreset"))
        {
            const auto name = xml->getStringAttribute ("name");
            if (name.isNotEmpty())
                return name;
        }

        return file.getFileNameWithoutExtension();
    }

    void refreshPresetList (int selectIndex = -1)
    {
        const int previousIndex = presetBox.getSelectedId() > 0
                                ? presetBox.getSelectedId() - 1
                                : -1;

        presetEntries.clear();
        presetEntries.push_back ({ "Init", PresetEntry::Kind::init, -1, {} });

        for (int i = 0; i < (int) factoryPresets.size(); ++i)
            presetEntries.push_back ({ factoryPresets[(size_t) i].name,
                                       PresetEntry::Kind::factory, i, {} });

        juce::Array<juce::File> files;
        presetDirectory.findChildFiles (files, juce::File::findFiles, false, "*.echomatrix.xml");
        files.sort();

        for (const auto& file : files)
            presetEntries.push_back ({ readPresetName (file), PresetEntry::Kind::user, -1, file });

        if (selectIndex < 0)
            selectIndex = previousIndex;

        updatingPresetList = true;
        presetBox.clear (juce::dontSendNotification);

        for (int i = 0; i < (int) presetEntries.size(); ++i)
            presetBox.addItem (presetEntries[(size_t) i].name, i + 1);

        if (selectIndex >= 0 && selectIndex < (int) presetEntries.size())
            presetBox.setSelectedId (selectIndex + 1, juce::dontSendNotification);
        else
            presetBox.setText ("Select preset...", juce::dontSendNotification);

        updatingPresetList = false;
    }

    void loadSelectedPreset()
    {
        const int index = presetBox.getSelectedId() - 1;
        if (index < 0 || index >= (int) presetEntries.size())
            return;

        const auto& entry = presetEntries[(size_t) index];
        presetNameEditor.setText (entry.name, juce::dontSendNotification);
        selectNone();
        if (cloud != nullptr)
            cloud->resetView();

        if (entry.kind == PresetEntry::Kind::init)
        {
            resetAll();
            statusLabel.setText ("Initialized", juce::dontSendNotification);
            return;
        }

        if (entry.kind == PresetEntry::Kind::factory)
        {
            if (entry.factoryIndex >= 0 && entry.factoryIndex < (int) factoryPresets.size())
            {
                applyPresetValues (factoryPresets[(size_t) entry.factoryIndex].values, true);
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

        std::map<juce::String, float> values;
        for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
        {
            if (child->hasTagName ("PARAM"))
            {
                const auto id = child->getStringAttribute ("id");
                if (id.isNotEmpty())
                    values[id] = (float) child->getStringAttribute ("value").getDoubleValue();
            }
        }

        applyPresetValues (values, true);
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

    void savePreset()
    {
        const auto displayName = presetNameEditor.getText().trim().isEmpty()
                               ? juce::String ("User Preset")
                               : presetNameEditor.getText().trim();
        const auto safeName = sanitisePresetName (displayName);
        const auto file = presetDirectory.getChildFile (safeName + ".echomatrix.xml");

        if (! presetDirectory.exists() && ! presetDirectory.createDirectory().wasOk())
        {
            statusLabel.setText ("Could not create preset folder", juce::dontSendNotification);
            return;
        }

        juce::XmlElement root ("EchoMatrixPreset");
        root.setAttribute ("name", displayName);
        root.setAttribute ("version", 1);

        for (const auto& item : processor.fStateUI.getMap())
        {
            auto* param = root.createNewChildElement ("PARAM");
            param->setAttribute ("id", juce::String (item.first));
            param->setAttribute ("value", (double) *item.second);
        }

        if (! root.writeTo (file))
        {
            statusLabel.setText ("Could not write preset file", juce::dontSendNotification);
            return;
        }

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
        presetNameEditor.setText (displayName, juce::dontSendNotification);
        statusLabel.setText ("Saved preset: " + displayName, juce::dontSendNotification);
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
    juce::ComboBox presetBox;
    juce::TextEditor presetNameEditor;
    juce::TextButton saveButton { "Save" };
    juce::TextButton deleteButton { "Delete" };
    juce::TextButton initButton { "Init" };
    juce::ToggleButton showZeroButton;
    juce::TextButton resetViewButton { "Reset View" };
    juce::Label statusLabel;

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
    juce::TextButton resetNodeButton { "Reset" };

    int selectedNode = -1;
    int selectedSource = -1;
    int selectedDestination = -1;
    bool updatingPresetList = false;

    juce::File presetDirectory;
    std::vector<FactoryPreset> factoryPresets;
    std::vector<PresetEntry> presetEntries;
};
