#include "TapeView.h"
#include <cmath>

using namespace juce;

namespace
{
    constexpr float kRmax = 70.3f, kRmin = 36.0f;       // μέγιστη/ελάχιστη ακτίνα καρουλιού (px)
    constexpr float kTapeSpeed = 129.0f;                // px/s: γραμμική ταχύτητα ταινίας (το πλήρες καρούλι κάνει 3.4 s/στροφή)
    constexpr double kMaxSeconds = RecorderEngine::kMaxTakeSeconds;
    constexpr float kMeterRangeDb = 62.0f;              // οθόνη μετρητή: -62..0 dBFS (το κατώφλι -40 πέφτει στο 35%)
    constexpr float kMeterX = 46.0f, kMeterW = 404.0f;

    const Colour kCassetteScreen { 0xff5b534c };
    const Colour kPackLight { 0xffbfb5aa }, kPackDark { 0xff968c81 };
    const Colour kLineGrey { 0xffa79d92 };
    const Colour kShadowBrown { 0xff503c28 };

    // ---- μικρά εργαλεία ζωγραφικής ----------------------------------------------------------
    Colour bodyAt (float y) { return hobby::mix (hobby::kBodyTop, hobby::kBodyBottom, y / (float) TapeView::kH); }

    // ανάγλυφο: σκιά κάτω-δεξιά + λευκή άκρη πάνω-αριστερά (όπως τα φίλτρα emb/embS του mockup)
    void embossUnder (Graphics& g, const Path& p, float sigma, float dy, float shadowAlpha, float hl, float hlAlpha)
    {
        Path sh (p);
        sh.applyTransform (AffineTransform::translation (0.0f, dy));
        DropShadow (kShadowBrown.withAlpha (shadowAlpha), roundToInt (sigma * 2.0f), { 0, 0 }).drawForPath (g, sh);
        Path h (p);
        h.applyTransform (AffineTransform::translation (-hl, -hl));
        g.setColour (Colours::white.withAlpha (hlAlpha));
        g.fillPath (h);
    }

    // γρήγορο θόλωμα Gauss (3 περάσματα box blur) για εικόνες ARGB
    void boxBlurPass (uint8* data, int w, int h, int stride, int r, bool horizontal)
    {
        if (r <= 0) return;
        const int len = horizontal ? w : h, lines = horizontal ? h : w;
        const int step = horizontal ? 4 : stride, lineStep = horizontal ? stride : 4;
        std::vector<uint8> tmp ((size_t) len * 4);
        const float inv = 1.0f / (float) (2 * r + 1);
        for (int ln = 0; ln < lines; ++ln)
        {
            uint8* base = data + (size_t) ln * lineStep;
            for (int c = 0; c < 4; ++c)
            {
                int sum = 0;
                for (int i = 0; i <= r && i < len; ++i) sum += base[(size_t) i * step + c];
                for (int i = 0; i < len; ++i)
                {
                    tmp[(size_t) i * 4 + c] = (uint8) jmin (255, (int) (sum * inv + 0.5f));
                    const int add = i + r + 1, sub = i - r;
                    if (add < len) sum += base[(size_t) add * step + c];
                    if (sub >= 0)  sum -= base[(size_t) sub * step + c];
                }
            }
            for (int i = 0; i < len; ++i)
                for (int c = 0; c < 4; ++c) base[(size_t) i * step + c] = tmp[(size_t) i * 4 + c];
        }
    }

    void gaussBlur (Image& img, float sigma)
    {
        Image::BitmapData bd (img, Image::BitmapData::readWrite);
        // 3 box blur με μεγέθη από το σ (Kovesi)
        const float wIdeal = std::sqrt (12.0f * sigma * sigma / 3.0f + 1.0f);
        int wl = (int) std::floor (wIdeal); if (wl % 2 == 0) --wl;
        const int wu = wl + 2;
        const int m = (int) std::lround ((12.0f * sigma * sigma - 3.0f * wl * wl - 12.0f * wl - 9.0f) / (-4.0f * wl - 4.0f));
        for (int i = 0; i < 3; ++i)
        {
            const int r = ((i < m ? wl : wu) - 1) / 2;
            boxBlurPass (bd.data, bd.width, bd.height, bd.lineStride, r, true);
            boxBlurPass (bd.data, bd.width, bd.height, bd.lineStride, r, false);
        }
    }

    Path folderPath()
    {
        Path p;
        p.startNewSubPath (-11.0f, -9.0f); p.lineTo (-2.5f, -9.0f); p.lineTo (0.5f, -6.0f); p.lineTo (13.0f, -6.0f);
        p.lineTo (13.0f, 8.5f); p.lineTo (-11.0f, 8.5f); p.closeSubPath();
        return p.createPathWithRoundedCorners (2.4f);
    }

    String formatTime (double s)
    {
        const int t = (int) std::floor (s + 1.0e-6);
        return String::formatted ("%02d:%02d:%02d", t / 3600, (t / 60) % 60, t % 60);
    }
}

// ---------------------------------------------------------------- κουμπιά
class TapeView::PedalButton : public Button
{
public:
    explicit PedalButton (TapeView& v) : Button ({}), view (v) { setMouseCursor (MouseCursor::PointingHandCursor); }

    void paintButton (Graphics& g, bool, bool down) override
    {
        const auto st = view.status;
        const float cx = (float) getWidth() * 0.5f, cy = (float) getHeight() * 0.5f;
        const float R = 40.0f, r = 31.0f;
        const float y0 = (float) getY() + cy;                         // για το διαβάθμιση του φόντου

        // βαθούλωμα: λευκή άκρη κάτω, σώμα στο χρώμα του φόντου, σκιά στην κορυφή
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillEllipse (Rectangle<float> (2 * R, 2 * R).withCentre ({ cx, cy + 1.8f }));
        g.setColour (bodyAt (y0));
        g.fillEllipse (Rectangle<float> (2 * R, 2 * R).withCentre ({ cx, cy }));
        {
            Path well; well.addEllipse (Rectangle<float> (2 * R, 2 * R).withCentre ({ cx, cy }));
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (well);
            g.setGradientFill (ColourGradient (kShadowBrown.withAlpha (0.4f), 0.0f, cy - R, kShadowBrown.withAlpha (0.0f), 0.0f, cy - R + 24.0f, false));
            g.fillRect (Rectangle<float> (cx - R, cy - R, 2 * R, 24.0f));
        }

        Colour face = hobby::kRingOff, symbol = kLineGrey;
        bool disc = false;
        switch (st.state)
        {
            case RecorderEngine::State::Armed:     face = hobby::kRingOff;  symbol = kLineGrey;           break;
            case RecorderEngine::State::Recording: face = hobby::kRed;      symbol = Colour (0xfffbf9f5);  break;
            case RecorderEngine::State::Stopped:   face = kCassetteScreen;  symbol = Colour (0xfffbf9f5); disc = true; break;
            case RecorderEngine::State::Error:     face = hobby::kPeach;    symbol = Colour (0xfffbf9f5); disc = true; break;
        }
        float faceAlpha = 1.0f;
        if (st.state == RecorderEngine::State::Recording)
            faceAlpha = 0.35f + 0.65f * hobby::pulse (view.blinkPhase);   // αναβοσβήνει όσο γράφει
        if (down) faceAlpha *= 0.92f;

        Path facePath; facePath.addEllipse (Rectangle<float> (2 * r, 2 * r).withCentre ({ cx, cy }));
        embossUnder (g, facePath, 1.2f, 1.5f, 0.30f, 0.8f, 0.95f);
        g.setColour (face.withAlpha (faceAlpha));
        g.fillPath (facePath);

        Path sym;
        if (disc) sym.addEllipse (Rectangle<float> (22.0f, 22.0f).withCentre ({ cx, cy }));
        else      sym.addRoundedRectangle (Rectangle<float> (20.0f, 20.0f).withCentre ({ cx, cy }), 3.2f);
        embossUnder (g, sym, 1.2f, 1.5f, 0.30f, 0.8f, 0.95f);
        g.setColour (symbol);
        g.fillPath (sym);
    }

private:
    TapeView& view;
};

class TapeView::FolderButton : public Button
{
public:
    explicit FolderButton (TapeView&) : Button ({}) { setMouseCursor (MouseCursor::PointingHandCursor); }   // χωρίς tooltip

    void paintButton (Graphics& g, bool, bool down) override
    {
        const float cx = (float) getWidth() * 0.5f, cy = (float) getHeight() * 0.5f;
        auto p = folderPath();
        p.applyTransform (AffineTransform::scale (0.8f).translated (cx, cy));
        embossUnder (g, p, 1.2f, 1.5f, 0.30f, 0.8f, 0.95f);
        g.setColour (bodyAt ((float) getY() + cy).withMultipliedBrightness (down ? 0.96f : 1.0f));
        g.fillPath (p);
    }
};

// ---------------------------------------------------------------- TapeView
TapeView::TapeView (RecorderEngine& e, std::function<void (const File&)> cb)
    : engine (e), onFolderChosen (std::move (cb)), typeface (hobby::loadTypeface())
{
    pedal = std::make_unique<PedalButton> (*this);
    folderBtn = std::make_unique<FolderButton> (*this);
    addAndMakeVisible (*pedal);
    addAndMakeVisible (*folderBtn);
    pedal->onClick = [this] { engine.pressButton(); };
    folderBtn->onClick = [this] { chooseFolder(); };
    setSize (kW, kH);
    setOpaque (true);
    packRadii (0.0, radiusL, radiusR);
    rebuildCassette (radiusL, radiusR);
    startTimerHz (30);
}

TapeView::~TapeView() { stopTimer(); }

void TapeView::resized()
{
    pedal->setBounds (Rectangle<int> (100, 100).withCentre ({ 240, 436 }));
    folderBtn->setBounds (Rectangle<int> (52, 52).withCentre ({ 432, 437 }));
}

void TapeView::chooseFolder()
{
    chooser = std::make_unique<FileChooser> (String::fromUTF8 ("Φάκελος αποθήκευσης των WAV"), engine.getFolder());
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f != File() && onFolderChosen) onFolderChosen (f);
                          });
}

void TapeView::packRadii (double progress, float& left, float& right)
{
    const float p = (float) jlimit (0.0, 1.0, progress);
    const float d = kRmax * kRmax - kRmin * kRmin;      // το εμβαδόν της ταινίας διατηρείται
    left  = std::round (std::sqrt (kRmax * kRmax - d * p) * 2.0f) * 0.5f;
    right = std::round (std::sqrt (kRmin * kRmin + d * p) * 2.0f) * 0.5f;
}

void TapeView::timerCallback()
{
    Status s;
    s.state = engine.getState();
    s.tapeFull = engine.isTapeFull();
    s.elapsed = engine.getElapsedSeconds();
    s.peakL = engine.getPeakL();
    s.peakR = engine.getPeakR();
    applyStatus (s, 1.0 / 30.0);
}

void TapeView::applyStatus (const Status& s, double dt)
{
    const auto old = status;
    status = s;

    auto toMeter = [] (float lin)
    {
        const float db = lin > 1.0e-6f ? 20.0f * std::log10 (lin) : -200.0f;
        return jlimit (0.0f, 1.0f, (db + kMeterRangeDb) / kMeterRangeDb);
    };
    meterL = jmax (toMeter (s.peakL), meterL * 0.86f);
    meterR = jmax (toMeter (s.peakR), meterR * 0.86f);
    repaint (16, 38, 448, 92);

    blinkPhase += dt / 1.1;
    const bool rec = s.state == RecorderEngine::State::Recording;
    if (rec || old.state != s.state || old.tapeFull != s.tapeFull) pedal->repaint();

    float rL, rR;
    packRadii (s.state == RecorderEngine::State::Armed ? 0.0 : s.elapsed / kMaxSeconds, rL, rR);
    if (rL != radiusL || rR != radiusR) { rebuildCassette (rL, rR); repaint (16, 152, 448, 220); }

    if (rec)
    {
        // κάθε καρούλι γυρίζει όσο γρήγορα τραβά την ταινία: μικρό καρούλι = γρήγορη περιστροφή
        hubAngleL -= (float) (dt * kTapeSpeed / radiusL);
        hubAngleR -= (float) (dt * kTapeSpeed / radiusR);
        repaint (16, 152, 448, 220);
    }
}

// ---------------------------------------------------------------- κασέτα (προ-ζωγραφισμένη και θολωμένη)
void TapeView::rebuildCassette (float rL, float rR)
{
    radiusL = rL; radiusR = rR;
    const float sc = spriteScale;                       // 2x για καθαρή εικόνα σε οθόνες retina
    cassetteBase = Image (Image::ARGB, roundToInt (448 * sc), roundToInt (220 * sc), true);
    {
        Graphics g (cassetteBase);
        // συντεταγμένες του mockup: το περιεχόμενο είχε translate(0,16) και η οθόνη αρχίζει στο (16,152)
        g.addTransform (AffineTransform::translation (-16.0f, -136.0f).scaled (sc));
        g.setImageResamplingQuality (Graphics::highResamplingQuality);

        auto packGrad = [] (float cx, float cy, float r)
        { return ColourGradient (kPackLight, cx - r, cy - r, kPackDark, cx + r, cy + r, false); };

        // ταινία (3 γραμμές) και κύλινδροι
        auto line = [&] (float x1, float y1, float x2, float y2)
        {
            Path l; l.startNewSubPath (x1, y1); l.lineTo (x2, y2);
            Path s; PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (s, l);
            embossUnder (g, s, 3.5f, 4.0f, 0.34f, 1.2f, 0.95f);
            g.setColour (kLineGrey); g.fillPath (s);
        };
        line (161.3f - rL, 222.3f, 83.4f, 323.4f);
        line (318.7f + rR, 218.1f, 396.9f, 321.9f);
        line (96.7f, 337.8f, 383.3f, 337.8f);
        for (float x : { 96.7f, 383.3f })
        {
            Path c; c.addEllipse (x - 14.8f, 323.8f - 14.8f, 29.6f, 29.6f);
            embossUnder (g, c, 3.5f, 4.0f, 0.34f, 1.2f, 0.95f);
            g.setGradientFill (packGrad (x, 323.8f, 14.8f)); g.fillPath (c);
        }

        // καρούλια + σκούρος πυρήνας
        auto reel = [&] (float cx, float r)
        {
            Path c; c.addEllipse (cx - r, 222.3f - r, 2 * r, 2 * r);
            embossUnder (g, c, 3.5f, 4.0f, 0.34f, 1.2f, 0.95f);
            g.setGradientFill (packGrad (cx, 222.3f, r)); g.fillPath (c);

            g.setColour (Colours::white.withAlpha (0.14f));
            g.fillEllipse (cx - 31.5f, 223.3f - 31.5f, 63.0f, 63.0f);
            g.setColour (kCassetteScreen);
            g.fillEllipse (cx - 31.5f, 222.3f - 31.5f, 63.0f, 63.0f);
            Path core; core.addEllipse (cx - 31.5f, 222.3f - 31.5f, 63.0f, 63.0f);
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (core);
            g.setGradientFill (ColourGradient (kShadowBrown.withAlpha (0.38f), 0.0f, 190.8f, kShadowBrown.withAlpha (0.0f), 0.0f, 204.8f, false));
            g.fillRect (cx - 31.5f, 190.8f, 63.0f, 14.0f);
        };
        reel (161.3f, rL);
        reel (318.7f, rR);

        // γυάλινο τραπέζιο με αντανακλάσεις και 4 μικρές βίδες
        Path trap;
        trap.startNewSubPath (138.2f, 300.6f); trap.lineTo (342.2f, 300.6f); trap.lineTo (359.7f, 346.2f); trap.lineTo (120.3f, 346.2f); trap.closeSubPath();
        auto glass = [] { ColourGradient gr (Colour (0xff6c645c), 0.0f, 300.6f, Colour (0xff524b44), 0.0f, 346.2f, false);
                          gr.addColour (0.55, Colour (0xff5b534c)); return gr; };
        auto rim = [] (float x0, float y0, float x1, float y1)
        {
            ColourGradient gr (Colours::white.withAlpha (0.65f), x0, y0, Colours::black.withAlpha (0.35f), x1, y1, false);
            gr.addColour (0.4, Colours::white.withAlpha (0.08f)); gr.addColour (0.75, Colours::black.withAlpha (0.12f));
            return gr;
        };
        embossUnder (g, trap, 1.2f, 1.5f, 0.30f, 0.8f, 0.95f);
        g.setGradientFill (glass()); g.fillPath (trap);
        {
            Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (trap);
            g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.30f), 0.0f, 300.0f, Colours::transparentWhite, 0.0f, 309.0f, false));
            g.fillRect (118.0f, 300.0f, 244.0f, 9.0f);
            Path a; a.startNewSubPath (140, 300); a.lineTo (176, 300); a.lineTo (150, 347); a.lineTo (114, 347); a.closeSubPath();
            g.setColour (Colours::white.withAlpha (0.10f)); g.fillPath (a);
            Path b; b.startNewSubPath (184, 300); b.lineTo (194, 300); b.lineTo (168, 347); b.lineTo (158, 347); b.closeSubPath();
            g.setColour (Colours::white.withAlpha (0.07f)); g.fillPath (b);
        }
        g.setGradientFill (rim (120.3f, 300.6f, 359.7f, 346.2f));
        g.strokePath (trap, PathStrokeType (1.6f, PathStrokeType::mitered));
        for (auto c : { Point<float> (170.5f, 314.3f), Point<float> (142.7f, 328.3f), Point<float> (304.6f, 314.3f), Point<float> (332.3f, 328.3f) })
        {
            g.setGradientFill (ColourGradient (Colour (0xff6c645c), 0.0f, c.y - 6.3f, Colour (0xff524b44), 0.0f, c.y + 6.3f, false));
            g.fillEllipse (c.x - 6.3f, c.y - 6.3f, 12.6f, 12.6f);
            g.setGradientFill (rim (c.x - 6.3f, c.y - 6.3f, c.x + 6.3f, c.y + 6.3f));
            g.drawEllipse (c.x - 6.3f, c.y - 6.3f, 12.6f, 12.6f, 1.4f);
            Path arc; arc.addCentredArc (c.x, c.y, 6.3f, 6.3f, 0.0f, -2.5f, -0.9f, true);
            g.setColour (Colours::white.withAlpha (0.45f)); g.strokePath (arc, PathStrokeType (1.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }
    }
    gaussBlur (cassetteBase, 2.4f * sc);

    if (hubSprite.isNull())
    {
        const int sz = roundToInt (56 * sc);
        hubSprite = Image (Image::ARGB, sz, sz, true);
        Graphics g (hubSprite);
        g.addTransform (AffineTransform::translation (28.0f, 28.0f).scaled (sc));
        Path ring; ring.addEllipse (-23.6f, -23.6f, 47.2f, 47.2f);
        Path rs; PathStrokeType (2.2f).createStrokedPath (rs, ring);
        for (int i = 0; i < 6; ++i)
        {
            Path sp; sp.startNewSubPath (0.0f, -15.2f); sp.lineTo (0.0f, -22.8f);
            Path ss; PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (ss, sp);
            ss.applyTransform (AffineTransform::rotation (MathConstants<float>::pi / 3.0f * (float) i));
            rs.addPath (ss);
        }
        embossUnder (g, rs, 1.2f, 1.5f, 0.30f, 0.8f, 0.95f);
        g.setColour (kLineGrey); g.fillPath (rs);
        gaussBlur (hubSprite, 2.4f * sc);
    }
}

// ---------------------------------------------------------------- ζωγραφική
void TapeView::paint (Graphics& g)
{
    hobby::drawBody (g, getLocalBounds());
    hobby::drawBrandMark (g, typeface, kW);
    paintTopScreen (g);
    paintCassette (g);
}

void TapeView::paintTopScreen (Graphics& g)
{
    hobby::drawBezel (g, { 11.0f, 33.0f, 458.0f, 102.0f }, { 16.0f, 38.0f, 448.0f, 92.0f }, hobby::kScreen, 18.0f);

    String word; Colour wc = hobby::kText;
    switch (status.state)
    {
        case RecorderEngine::State::Armed:     word = "ARMED";   wc = hobby::kSage;  break;
        case RecorderEngine::State::Recording: word = "REC";     wc = hobby::kRed;   break;
        case RecorderEngine::State::Stopped:   word = "STOPPED"; wc = hobby::kText;  break;
        case RecorderEngine::State::Error:     word = "ERROR";   wc = hobby::kPeach; break;
    }
    g.setFont (hobby::makeFont (typeface, 19.0f));
    g.setColour (wc);
    g.drawSingleLineText (word, 30, 64, Justification::left);
    g.setColour (hobby::kText.withAlpha (status.state == RecorderEngine::State::Armed ? 0.45f : 1.0f));
    g.drawSingleLineText (formatTime (status.state == RecorderEngine::State::Armed ? 0.0 : status.elapsed), 240, 64, Justification::horizontallyCentred);

    g.setFont (hobby::makeFont (typeface, 12.0f));
    g.setColour (hobby::kIconGrey);
    g.drawSingleLineText ("WAV", 450, 63, Justification::right);
    g.drawSingleLineText ("L", 30, 96, Justification::left);
    g.drawSingleLineText ("R", 30, 113, Justification::left);

    const float levels[2] = { meterL, meterR };
    for (int i = 0; i < 2; ++i)
    {
        const float y = i == 0 ? 88.0f : 105.0f;
        g.setColour (hobby::kMuted);
        g.fillRoundedRectangle (kMeterX, y, kMeterW, 8.0f, 4.0f);
        const float w = kMeterW * levels[i];
        if (w > 1.0f) { g.setColour (hobby::kPeach); g.fillRoundedRectangle (kMeterX, y, jmax (8.0f, w), 8.0f, 4.0f); }
    }
    // λευκή γραμμή στο κατώφλι έναρξης (-40 dBFS)
    const float tx = kMeterX + kMeterW * (kMeterRangeDb + (float) RecorderEngine::kThresholdDb) / kMeterRangeDb;
    g.setColour (Colours::white);
    g.fillRect (tx - 1.0f, 84.0f, 2.0f, 34.0f);
}

void TapeView::paintCassette (Graphics& g)
{
    const Rectangle<float> bezel (11.0f, 147.0f, 458.0f, 230.0f), screen (16.0f, 152.0f, 448.0f, 220.0f);
    Path bp; bp.addRoundedRectangle (bezel, 28.0f);
    DropShadow (kShadowBrown.withAlpha (0.28f), 6, { 0, 3 }).drawForPath (g, bp);
    g.setGradientFill (ColourGradient (Colour (0xfffbf8f3), bezel.getX(), bezel.getY(), Colour (0xffcfc3b4), bezel.getRight(), bezel.getBottom(), false));
    g.fillPath (bp);
    g.setColour (Colours::white.withAlpha (0.9f));
    g.fillRoundedRectangle (screen.translated (0.0f, 1.0f), 23.0f);
    g.setColour (kCassetteScreen);
    g.fillRoundedRectangle (screen, 23.0f);

    Path sp; sp.addRoundedRectangle (screen, 23.0f);
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (sp);
    g.setGradientFill (ColourGradient (Colour (0xff1c1510).withAlpha (0.5f), 0.0f, screen.getY(), Colours::transparentBlack, 0.0f, screen.getY() + 22.0f, false));
    g.fillRect (screen);

    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (cassetteBase, screen, RectanglePlacement::stretchToFit);

    // καρούλια που γυρίζουν (θολωμένα sprites)
    auto hub = [&] (float cx, float angle)
    {
        const Point<float> c (16.0f + cx - 16.0f, 152.0f + 222.3f - 136.0f);     // κέντρο στο παράθυρο
        const float half = (float) hubSprite.getWidth() * 0.5f;
        auto t = AffineTransform::translation (-half, -half).rotated (angle).scaled (1.0f / spriteScale).translated (c.x, c.y);
        g.drawImageTransformed (hubSprite, t);
    };
    hub (161.3f, hubAngleL);
    hub (318.7f, hubAngleR);

    g.setColour (Colours::white.withAlpha (0.08f));          // ελαφριά ομίχλη τζαμιού
    g.fillRect (screen);

    // τρεις πλάγιες γραμμές κάτω δεξιά
    Path lines;
    for (float k : { 6.0f, 12.0f, 18.0f }) { lines.startNewSubPath (452.0f, 360.0f - k); lines.lineTo (452.0f - k, 360.0f); }
    g.setColour (Colour (0xff2a1c10).withAlpha (0.16f));
    g.strokePath (lines, PathStrokeType (2.8f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (0.0f, 1.3f));
    g.setColour (Colour (0xff8f857c).withAlpha (0.75f));
    g.strokePath (lines, PathStrokeType (2.8f, PathStrokeType::curved, PathStrokeType::rounded));
}
