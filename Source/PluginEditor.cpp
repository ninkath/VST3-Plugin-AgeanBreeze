#include "PluginEditor.h"
#include "GUI/Painting.h"

using namespace juce;

namespace
{
    const Rectangle<float> enclosure { 8.0f, 8.0f, 964.0f, 684.0f };
    constexpr float footY = 604.0f, ledY = 516.0f;
    constexpr float xRipple = 190.0f, xMult = 490.0f, xFall = 720.0f;

    /** The watercolor is the slow part (~0.3 s), so it is painted once and shared by every editor. */
    const Image& getPainting()
    {
        static Image img = []
        {
            const int w = (int) enclosure.getWidth(), h = (int) enclosure.getHeight();
            std::vector<uint8_t> rgb ((size_t) w * (size_t) h * 3);
            Painting::paintWatercolor (rgb.data(), w, h);
            Image im (Image::RGB, w, h, false);
            Image::BitmapData bd (im, Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const auto* p = rgb.data() + ((size_t) y * (size_t) w + (size_t) x) * 3;
                    bd.setPixelColour (x, y, Colour (p[0], p[1], p[2]));
                }
            return im;
        }();
        return img;
    }

    void drawScrew (Graphics& g, Point<float> c)
    {
        const float r = 7.5f;
        g.setColour (Colours::black.withAlpha (0.4f));
        g.fillEllipse (Rectangle<float> (r * 2.0f + 2.0f, r * 2.0f + 2.0f).withCentre (c.translated (0.8f, 1.4f)));
        g.setGradientFill (ColourGradient (Colour (0xfff5f6f8), c.x - r * 0.6f, c.y - r * 0.8f, Colour (0xff5c6169), c.x + r, c.y + r, true));
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (Colour (0xff2c3036));
        g.drawLine (c.x - r * 0.65f, c.y - r * 0.2f, c.x + r * 0.65f, c.y + r * 0.2f, 1.6f);
    }

    /** A loose, hand-drawn ink wave under the section names. */
    void inkWave (Graphics& g, float x0, float x1, float y)
    {
        Path p;
        p.startNewSubPath (x0, y);
        for (float x = x0; x <= x1; x += 3.0f)
            p.lineTo (x, y + 3.0f * std::sin ((x - x0) * 0.06f) * (1.0f - std::abs ((x - x0) / (x1 - x0) - 0.5f)));
        g.setColour (Ink::shadow.withAlpha (0.4f));
        g.strokePath (p, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (1.0f, 1.5f));
        g.setColour (Ink::white.withAlpha (0.9f));
        g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
    }
}

//==============================================================================
BreezePanel::BreezePanel (AgeanBreezeProcessor& p)
    : processor (p),
      input       (p.apvts, IDs::input,       "input",  46),
      mix         (p.apvts, IDs::mix,         "mix",    46),
      spread      (p.apvts, IDs::spread,      "spread", 46),
      phaserSpeed (p.apvts, IDs::phaserSpeed, "speed",  100),
      cvSpeed     (p.apvts, IDs::cvSpeed,     "speed",  92),
      cvDepth     (p.apvts, IDs::cvDepth,     "depth",  92),
      phaserSync  (*p.apvts.getParameter (IDs::phaserSync),  "free", "sync", "ripple tempo"),
      cvSync      (*p.apvts.getParameter (IDs::cvSync),      "free", "sync", "fall tempo"),
      order       (*p.apvts.getParameter (IDs::order),       "R>W",  "W>R",  "order"),
      mode        (*p.apvts.getParameter (IDs::cvMode),      "C",    "V",    "chorus / vibrato"),
      intensity   (*p.apvts.getParameter (IDs::cvIntensity), "-",    "+",    "intensity"),
      phaserSwitch (*p.apvts.getParameter (IDs::phaserOn)),
      multSwitch   (*p.apvts.getParameter (IDs::multiplier)),
      cvSwitch     (*p.apvts.getParameter (IDs::cvOn))
{
    setLookAndFeel (&lnf);

    input.setTooltip ("Input gain");
    mix.setTooltip ("Dry / effect mix");
    spread.setTooltip ("Stereo spread: how far apart the left and right sweeps run");
    phaserSpeed.setTooltip ("Ripple (phaser) speed. With tempo sync on, picks a note length.");
    cvSpeed.setTooltip ("WaterFall speed. With tempo sync on, picks a note length.");
    cvDepth.setTooltip ("WaterFall depth");
    phaserSync.setTooltip ("Ripple LFO: free running or locked to the song tempo");
    cvSync.setTooltip ("WaterFall LFO: free running or locked to the song tempo");
    order.setTooltip ("Ripple into WaterFall, or WaterFall into Ripple");
    mode.setTooltip ("C = chorus (half dry, half wet)   V = vibrato (all wet, pure pitch wobble)");
    intensity.setTooltip ("-  classic sweep     +  deep, seasick sweep");
    phaserSwitch.setTooltip ("Ripple on / off");
    multSwitch.setTooltip ("3x: triples the WaterFall speed, spinning up like a rotary speaker");
    cvSwitch.setTooltip ("WaterFall on / off");
    nameplate.setTooltip ("Factory presets: arrows to step, click the name for the list");

    for (auto* c : std::initializer_list<Component*> { &input, &mix, &spread, &phaserSpeed, &cvSpeed, &cvDepth,
                                                       &phaserSync, &cvSync, &order, &mode, &intensity,
                                                       &phaserSwitch, &multSwitch, &cvSwitch, &nameplate })
        addAndMakeVisible (*c);

    nameplate.onStep = [this] (int d)
    {
        const int n = processor.getNumPrograms();
        processor.setCurrentProgram ((processor.getCurrentProgram() + d + n) % n);
        tick();
    };
    nameplate.onOpenList = [this] { showPresetList(); };

    tick();
    setSize (designWidth, designHeight);
}

BreezePanel::~BreezePanel()
{
    setLookAndFeel (nullptr);
}

void BreezePanel::showPresetList()
{
    PopupMenu m;
    for (int i = 0; i < processor.getNumPrograms(); ++i)
        m.addItem (i + 1, processor.getProgramName (i), true, i == processor.getCurrentProgram());
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&nameplate).withMinimumWidth (nameplate.getWidth()),
                     [safe = SafePointer<BreezePanel> (this)] (int r)
                     {
                         if (safe != nullptr && r > 0) { safe->processor.setCurrentProgram (r - 1); safe->tick(); }
                     });
}

void BreezePanel::resized()
{
    auto place = [] (Component& c, float cx, float top, int w, int h) { c.setBounds (roundToInt (cx - (float) w * 0.5f), (int) top, w, h); };

    // Top utility strip
    place (input,  84.0f,  26.0f, 76, 92);
    place (mix,    160.0f, 26.0f, 76, 92);
    place (spread, 236.0f, 26.0f, 76, 92);
    nameplate.setBounds (330, 30, 320, 58);
    place (phaserSync, 724.0f, 34.0f, 92, 54);
    place (cvSync,     812.0f, 34.0f, 92, 54);
    place (order,      898.0f, 34.0f, 92, 54);

    // Ripple
    place (phaserSpeed, xRipple, 290.0f, 140, 150);

    // WaterFall
    place (cvSpeed, 640.0f, 294.0f, 130, 140);
    place (cvDepth, 800.0f, 294.0f, 130, 140);
    place (mode,      640.0f, 436.0f, 120, 54);
    place (intensity, 800.0f, 436.0f, 120, 54);

    // Footswitches
    place (phaserSwitch, xRipple, footY - 42.0f, 84, 84);
    place (multSwitch,   xMult,   footY - 42.0f, 84, 84);
    place (cvSwitch,     xFall,   footY - 42.0f, 84, 84);
}

void BreezePanel::renderBackground()
{
    background = Image (Image::ARGB, designWidth * 2, designHeight * 2, true);
    Graphics g (background);
    g.addTransform (AffineTransform::scale (2.0f));

    // Outside the enclosure
    g.setColour (Colour (0xff04242b));
    g.fillAll();

    // Painted enclosure with rounded corners
    {
        Graphics::ScopedSaveState s (g);
        Path shape;
        shape.addRoundedRectangle (enclosure, 26.0f);
        g.reduceClipRegion (shape);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (getPainting(), enclosure);

        // Clear-coat sheen from the top left, and a bevel
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), enclosure.getX(), enclosure.getY(),
                                           Colours::transparentWhite, enclosure.getX() + 420.0f, enclosure.getY() + 300.0f, false));
        g.fillRect (enclosure);
        g.setColour (Colours::white.withAlpha (0.25f));
        g.strokePath (shape, PathStrokeType (2.0f), AffineTransform::translation (0.0f, 1.0f));
        g.setColour (Colours::black.withAlpha (0.45f));
        g.strokePath (shape, PathStrokeType (3.0f), AffineTransform::translation (0.0f, -1.5f));
    }

    for (auto c : { Point<float> (30.0f, 30.0f), Point<float> (950.0f, 30.0f), Point<float> (30.0f, 670.0f), Point<float> (950.0f, 670.0f) })
        drawScrew (g, c);

    // Brush-script title over the sun
    {
        const auto r = Rectangle<float> (180.0f, 104.0f, 620.0f, 120.0f);
        const auto f = Ink::script (96.0f);
        g.setFont (f);
        for (int i = 6; i > 0; --i)
        {
            g.setColour (Ink::shadow.withAlpha (0.06f));
            g.drawText ("Agean Breeze", r.translated (2.0f + (float) i * 0.6f, 3.0f + (float) i * 0.8f), Justification::centred, false);
        }
        g.setColour (Colour (0xffc2452e).withAlpha (0.85f));
        g.drawText ("Agean Breeze", r.translated (1.5f, 1.5f), Justification::centred, false);
        g.setColour (Ink::white);
        g.drawText ("Agean Breeze", r, Justification::centred, false);
    }
    Ink::drawInk (g, "analog phase  &  bucket-brigade chorus / vibrato", Rectangle<float> (180.0f, 218.0f, 620.0f, 24.0f),
                  Ink::hand (19.0f), Justification::centred, Ink::white.withAlpha (0.92f));

    // Section names
    Ink::drawInk (g, "Ripple", Rectangle<float> (xRipple - 120.0f, 244.0f, 240.0f, 46.0f), Ink::script (38.0f), Justification::centred);
    inkWave (g, xRipple - 60.0f, xRipple + 60.0f, 290.0f);
    Ink::drawInk (g, "WaterFall", Rectangle<float> (xFall - 160.0f, 244.0f, 320.0f, 46.0f), Ink::script (38.0f), Justification::centred);
    inkWave (g, xFall - 80.0f, xFall + 80.0f, 290.0f);

    // Footswitch names
    Ink::drawInk (g, "ripple",    Rectangle<float> (xRipple - 80.0f, 648.0f, 160.0f, 30.0f), Ink::script (24.0f), Justification::centred);
    Ink::drawInk (g, "3x",        Rectangle<float> (xMult - 80.0f,   648.0f, 160.0f, 30.0f), Ink::script (26.0f), Justification::centred);
    Ink::drawInk (g, "waterfall", Rectangle<float> (xFall - 80.0f,   648.0f, 160.0f, 30.0f), Ink::script (24.0f), Justification::centred);
}

void BreezePanel::paint (Graphics& g)
{
    if (background.isNull())
        renderBackground();
    g.drawImage (background, getLocalBounds().toFloat());

    drawJewelLed (g, { xRipple, ledY }, 9.0f, Ink::amber, ledPhaser);
    drawJewelLed (g, { xMult, ledY }, 9.0f, Ink::magenta, ledMult);
    drawJewelLed (g, { xFall, ledY }, 9.0f, Ink::aqua, ledCv);
}

void BreezePanel::tick()
{
    const auto& e = processor.getEngine();
    auto v = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load() > 0.5f; };

    // LEDs: on/off, gently pulsing with their LFO; the 3x LED brightens as the rotor spins up
    const float lp = v (IDs::phaserOn) ? 0.75f + 0.25f * e.getPhaserLfo() : 0.0f;
    const float lc = v (IDs::cvOn) ? 0.75f + 0.25f * e.getChorusLfo() : 0.0f;
    const float lm = jlimit (0.0f, 1.0f, (e.getMultiplier() - 1.0f) / 2.0f);
    const float lmShown = v (IDs::multiplier) ? jmax (0.35f, lm) : lm;
    if (std::abs (lp - ledPhaser) > 0.01f || std::abs (lc - ledCv) > 0.01f || std::abs (lmShown - ledMult) > 0.01f)
    {
        ledPhaser = lp; ledCv = lc; ledMult = lmShown;
        for (float x : { xRipple, xMult, xFall })
            repaint (Rectangle<float> (90.0f, 90.0f).withCentre ({ x, ledY }).toNearestInt());
    }

    input.setValueText (processor.apvts.getParameter (IDs::input)->getCurrentValueAsText());
    mix.setValueText (processor.apvts.getParameter (IDs::mix)->getCurrentValueAsText());
    spread.setValueText (processor.apvts.getParameter (IDs::spread)->getCurrentValueAsText());
    phaserSpeed.setValueText (processor.speedText (true));
    cvDepth.setValueText (processor.apvts.getParameter (IDs::cvDepth)->getCurrentValueAsText());
    {
        auto t = processor.speedText (false);
        if (v (IDs::multiplier)) t << "  x3";
        cvSpeed.setValueText (t);
    }
    nameplate.setText (processor.getProgramName (processor.getCurrentProgram()));
}

//==============================================================================
AgeanBreezeEditor::AgeanBreezeEditor (AgeanBreezeProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    addAndMakeVisible (panel);
    setResizable (true, false);
    setResizeLimits (BreezePanel::designWidth * 6 / 10, BreezePanel::designHeight * 6 / 10,
                     BreezePanel::designWidth * 3 / 2, BreezePanel::designHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) BreezePanel::designWidth / (double) BreezePanel::designHeight);
    setSize (BreezePanel::designWidth * 9 / 10, BreezePanel::designHeight * 9 / 10);
    startTimerHz (30);
}

void AgeanBreezeEditor::paint (Graphics& g) { g.fillAll (Colour (0xff04242b)); }

void AgeanBreezeEditor::resized()
{
    panel.setBounds (0, 0, BreezePanel::designWidth, BreezePanel::designHeight);
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) BreezePanel::designWidth));
}
