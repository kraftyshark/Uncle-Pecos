#include "PluginEditor.h"

using namespace unclepecos;

namespace
{
    const juce::Colour darkBrown  { 0xff3b2416 };
    const juce::Colour wood       { 0xff8a5530 };
    const juce::Colour woodDark   { 0xff5e3519 };
    const juce::Colour cream      { 0xfff6e7c8 };
    const juce::Colour parchment  { 0xfff3e2c0 };
    const juce::Colour sand       { 0xffeccf95 };
    const juce::Colour terracotta { 0xffc8553d };
    const juce::Colour sunset     { 0xfff2a65a };
    const juce::Colour turquoise  { 0xff2aa59a };
    const juce::Colour cactus     { 0xff4f7f3b };
    const juce::Colour cactusDark { 0xff3a6229 };

    juce::String pickFace (std::initializer_list<const char*> names)
    {
        const auto installed = juce::Font::findAllTypefaceNames();
        for (auto* n : names) if (installed.contains (n, true)) return n;
        return {};
    }
    const juce::String& westernFace() { static const juce::String f = pickFace ({ "Rockwell Extra Bold", "Rockwell", "Playbill", "Cooper Black", "Bernard MT Condensed", "Georgia" }); return f; }
    // classic wanted-poster lettering (condensed slab / "Tuscan" faces)
    const juce::String& posterFace() { static const juce::String f = pickFace ({ "Playbill", "Rosewood Std", "Rockwell Extra Bold", "Rockwell", "Georgia" }); return f; }
    bool posterFaceIsCondensed() { return posterFace().equalsIgnoreCase ("Playbill") || posterFace().equalsIgnoreCase ("Rosewood Std"); }

    // Builds wanted-poster title lettering as a path: tall, condensed slab serifs
    juce::Path posterText (const juce::String& text, float height)
    {
        const bool condensed = posterFaceIsCondensed();
        const auto font = posterFace().isNotEmpty() ? juce::Font (juce::FontOptions (posterFace(), condensed ? height * 1.25f : height, juce::Font::bold))
                                                    : juce::Font (juce::FontOptions (height, juce::Font::bold));
        juce::GlyphArrangement ga;
        ga.addLineOfText (font, text, 0.0f, 0.0f);
        juce::Path p; ga.createPath (p);
        if (! condensed) p.applyTransform (juce::AffineTransform::scale (0.78f, 1.30f));   // squeeze tall & narrow like poster type
        return p;
    }

    void drawPosterTitle (juce::Graphics& g, juce::Path t, juce::Colour fill, juce::Colour inlay, float outline)
    {
        const auto b = t.getBounds();
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (t, juce::AffineTransform::translation (outline * 0.8f, outline));
        g.setColour (juce::Colour (0xfff3e2c0));
        g.strokePath (t, juce::PathStrokeType (outline, juce::PathStrokeType::mitered, juce::PathStrokeType::square));
        g.setColour (fill);
        g.fillPath (t);
        // thin inline stripe through the letters, like old wood type
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (t);
        g.setColour (inlay);
        g.fillRect (b.getX(), b.getY() + b.getHeight() * 0.40f, b.getWidth(), juce::jmax (1.5f, b.getHeight() * 0.06f));
        g.fillRect (b.getX(), b.getY() + b.getHeight() * 0.56f, b.getWidth(), juce::jmax (1.0f, b.getHeight() * 0.025f));
    }

    const juce::String& serifFace()   { static const juce::String f = pickFace ({ "Rockwell", "Georgia", "Cambria", "Times New Roman" }); return f; }

    juce::Font western (float size)
    {
        return westernFace().isNotEmpty() ? juce::Font (juce::FontOptions (westernFace(), size, juce::Font::bold))
                                          : juce::Font (juce::FontOptions (size, juce::Font::bold));
    }
    juce::Font serif (float size, bool bold = true)
    {
        const auto style = bold ? juce::Font::bold : juce::Font::plain;
        return serifFace().isNotEmpty() ? juce::Font (juce::FontOptions (serifFace(), size, style)) : juce::Font (juce::FontOptions (size, style));
    }

    // ---------------------------------------------------------------- Uncle Pecos himself
    void drawMouse (juce::Graphics& g, juce::Rectangle<float> r, bool fullBodyHead = false)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        const auto c = r.getCentre().translated (0, s * 0.08f);
        auto at = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (c.x + (x - w * 0.5f) * s, c.y + (y - h * 0.5f) * s, w * s, h * s); };
        const float line = s * 0.018f;
        const juce::Colour fur (0xff9d9aa3), furDark (0xff6f6b77), pink (0xfff4a6b7);

        // bandana (the full-body version wears it on the torso instead)
        if (! fullBodyHead)
        {
        juce::Path band;
        band.startNewSubPath (c.x - 0.21f * s, c.y + 0.25f * s);
        band.lineTo (c.x + 0.21f * s, c.y + 0.25f * s);
        band.lineTo (c.x, c.y + 0.44f * s);
        band.closeSubPath();
        g.setColour (juce::Colour (0xffc0392b)); g.fillPath (band);
        g.setColour (darkBrown); g.strokePath (band, juce::PathStrokeType (line));
        g.setColour (cream);
        for (auto pt : { juce::Point<float> (-0.09f, 0.29f), juce::Point<float> (0.08f, 0.30f), juce::Point<float> (0.0f, 0.37f) })
            g.fillEllipse (at (pt.x, pt.y, 0.035f, 0.035f));
        }

        // big round ears
        for (float side : { -1.0f, 1.0f })
        {
            auto ear = at (side * 0.33f, -0.10f, 0.36f, 0.36f);
            g.setColour (fur); g.fillEllipse (ear);
            g.setColour (furDark); g.drawEllipse (ear, line);
            g.setColour (pink); g.fillEllipse (ear.reduced (ear.getWidth() * 0.2f));
        }
        // head
        auto head = at (0.0f, 0.06f, 0.52f, 0.46f);
        g.setGradientFill (juce::ColourGradient (fur.brighter (0.25f), head.getCentreX(), head.getY(), fur.darker (0.2f), head.getCentreX(), head.getBottom(), false));
        g.fillEllipse (head);
        g.setColour (furDark); g.drawEllipse (head, line);
        // snout
        auto snout = at (0.0f, 0.17f, 0.26f, 0.18f);
        g.setColour (juce::Colour (0xffcfccd4)); g.fillEllipse (snout);
        // eyes
        for (float side : { -1.0f, 1.0f })
        {
            g.setColour (juce::Colour (0xff1b1b1b)); g.fillEllipse (at (side * 0.11f, 0.03f, 0.07f, 0.09f));
            g.setColour (juce::Colours::white); g.fillEllipse (at (side * 0.11f + 0.012f, 0.015f, 0.025f, 0.025f));
        }
        // nose, whiskers, smile
        g.setColour (pink.darker (0.15f)); g.fillEllipse (at (0.0f, 0.12f, 0.08f, 0.06f));
        g.setColour (darkBrown.withAlpha (0.8f));
        for (float side : { -1.0f, 1.0f })
            for (int k = 0; k < 3; ++k)
                g.drawLine (c.x + side * 0.07f * s, c.y + (0.15f + 0.02f * (float) k) * s, c.x + side * 0.30f * s, c.y + (0.11f + 0.05f * (float) k) * s, line * 0.6f);
        if (fullBodyHead)
        {
            // long handlebar mustache: sweeps way past the cheeks and curls up at the tips
            const float my = c.y + 0.165f * s;
            juce::Path half;
            half.startNewSubPath (c.x, my - 0.02f * s);
            half.cubicTo (c.x + 0.16f * s, my - 0.07f * s, c.x + 0.34f * s, my + 0.03f * s, c.x + 0.52f * s, my - 0.01f * s);
            half.cubicTo (c.x + 0.62f * s, my - 0.03f * s, c.x + 0.66f * s, my - 0.13f * s, c.x + 0.59f * s, my - 0.17f * s);   // curl up
            half.cubicTo (c.x + 0.55f * s, my - 0.19f * s, c.x + 0.52f * s, my - 0.13f * s, c.x + 0.57f * s, my - 0.12f * s);   // curl tip
            half.cubicTo (c.x + 0.60f * s, my - 0.07f * s, c.x + 0.55f * s, my + 0.05f * s, c.x + 0.40f * s, my + 0.07f * s);
            half.cubicTo (c.x + 0.25f * s, my + 0.10f * s, c.x + 0.08f * s, my + 0.06f * s, c.x, my + 0.045f * s);
            half.closeSubPath();
            juce::Path m (half);
            m.addPath (half, juce::AffineTransform::scale (-1.0f, 1.0f, c.x, 0.0f));
            m.setUsingNonZeroWinding (true);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e4e8), c.x, my - 0.05f * s, juce::Colour (0xff8a8a92), c.x, my + 0.1f * s, false));
            g.fillPath (m);
            g.setColour (juce::Colour (0xff4a4a50));
            g.strokePath (m, juce::PathStrokeType (line * 0.7f));
            g.setColour (juce::Colour (0x55606068));   // hair strands
            for (float side : { -1.0f, 1.0f })
                for (int k = 0; k < 4; ++k)
                    g.drawLine (c.x + side * (0.06f + 0.09f * (float) k) * s, my + 0.005f * s, c.x + side * (0.13f + 0.09f * (float) k) * s, my + 0.03f * s, line * 0.4f);
            g.setColour (pink.darker (0.15f)); g.fillEllipse (at (0.0f, 0.12f, 0.08f, 0.06f));   // nose back on top
        }
        else
        {
            juce::Path smile;
            smile.startNewSubPath (c.x - 0.06f * s, c.y + 0.20f * s);
            smile.quadraticTo (c.x, c.y + 0.26f * s, c.x + 0.06f * s, c.y + 0.20f * s);
            g.strokePath (smile, juce::PathStrokeType (line, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // cowboy hat: curled brim + pinched crown (sits a little higher so his eyes show)
        juce::Graphics::ScopedSaveState hatLift (g);
        g.addTransform (juce::AffineTransform::translation (0.0f, -0.07f * s));
        juce::Path brim;
        brim.startNewSubPath (c.x - 0.50f * s, c.y - 0.20f * s);
        brim.quadraticTo (c.x - 0.36f * s, c.y - 0.06f * s, c.x, c.y - 0.08f * s);
        brim.quadraticTo (c.x + 0.36f * s, c.y - 0.06f * s, c.x + 0.50f * s, c.y - 0.20f * s);
        brim.quadraticTo (c.x + 0.40f * s, c.y - 0.13f * s, c.x, c.y - 0.15f * s);
        brim.quadraticTo (c.x - 0.40f * s, c.y - 0.13f * s, c.x - 0.50f * s, c.y - 0.20f * s);
        brim.closeSubPath();
        juce::Path crown;
        crown.startNewSubPath (c.x - 0.22f * s, c.y - 0.14f * s);
        crown.quadraticTo (c.x - 0.25f * s, c.y - 0.36f * s, c.x - 0.16f * s, c.y - 0.42f * s);
        crown.quadraticTo (c.x - 0.06f * s, c.y - 0.36f * s, c.x, c.y - 0.40f * s);     // pinch
        crown.quadraticTo (c.x + 0.06f * s, c.y - 0.36f * s, c.x + 0.16f * s, c.y - 0.42f * s);
        crown.quadraticTo (c.x + 0.25f * s, c.y - 0.36f * s, c.x + 0.22f * s, c.y - 0.14f * s);
        crown.closeSubPath();
        const juce::Colour hat (0xff9a6233);
        g.setGradientFill (juce::ColourGradient (hat.brighter (0.3f), c.x, c.y - 0.42f * s, hat.darker (0.3f), c.x, c.y - 0.12f * s, false));
        g.fillPath (crown);
        g.setColour (darkBrown); g.strokePath (crown, juce::PathStrokeType (line));
        g.setColour (darkBrown); g.fillRect (c.x - 0.215f * s, c.y - 0.21f * s, 0.43f * s, 0.055f * s);   // hat band
        g.setColour (juce::Colour (0xffd9d9d9)); g.fillEllipse (at (0.0f, -0.183f, 0.05f, 0.05f));        // silver concho
        g.setGradientFill (juce::ColourGradient (hat.brighter (0.2f), c.x, c.y - 0.2f * s, hat.darker (0.35f), c.x, c.y - 0.06f * s, false));
        g.fillPath (brim);
        g.setColour (darkBrown); g.strokePath (brim, juce::PathStrokeType (line));
    }

    // Full-body Uncle Pecos: hat, mustache, bandana, plaid shirt, vest + star, buckle, chaps, boots & spurs
    void drawMouseFull (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float u = r.getHeight() / 200.0f;
        const float cx = r.getX() + 75.0f * u, y0 = r.getY();
        auto P = [&] (float x, float y) { return juce::Point<float> (cx + x * u, y0 + y * u); };
        auto R = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (cx + x * u, y0 + y * u, w * u, h * u); };
        const float line = 1.6f * u;
        const juce::Colour fur (0xff9d9aa3), leather (0xff7a4422), leatherDark (0xff4f2a14), denim (0xff3d5a8a), shirt (0xffb8342a), gold (0xffe8b53b);

        // tail
        juce::Path tail;
        tail.startNewSubPath (P (14, 150));
        tail.cubicTo (P (52, 160), P (66, 140), P (58, 118));
        tail.cubicTo (P (52, 104), P (66, 96), P (72, 104));
        g.setColour (juce::Colour (0xffe8a3b3)); g.strokePath (tail, juce::PathStrokeType (3.2f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // legs: jeans + fringed chaps
        for (float side : { -1.0f, 1.0f })
        {
            const float lx = side < 0 ? -23.0f : 4.0f;
            auto leg = R (lx, 150, 19, 34);
            g.setColour (denim); g.fillRoundedRectangle (leg, 4.0f * u);
            auto chap = R (side < 0 ? lx - 2.0f : lx + 9.0f, 152, 12, 30);
            g.setColour (leather); g.fillRoundedRectangle (chap, 3.0f * u);
            g.setColour (leatherDark);
            const float fx = side < 0 ? chap.getX() : chap.getRight();
            for (int k = 0; k < 7; ++k)
                g.drawLine (fx, chap.getY() + (float) k * 4.0f * u, fx + side * 4.5f * u, chap.getY() + (float) k * 4.0f * u + 2.0f * u, 1.2f * u);
            g.drawRoundedRectangle (chap, 3.0f * u, 1.0f * u);
        }
        // cowboy boots with pointed toes, heels and star spurs
        for (float side : { -1.0f, 1.0f })
        {
            const float bx = side < 0 ? -24.0f : 4.0f;
            auto shaft = R (bx, 176, 20, 16);
            g.setColour (leather); g.fillRoundedRectangle (shaft, 2.0f * u);
            juce::Path foot;
            const float toeDir = side;
            const auto fs = P (bx + (side < 0 ? 20.0f : 0.0f), 190), fe = P (bx + (side < 0 ? 0.0f : 20.0f), 190);
            foot.startNewSubPath (fs);
            foot.lineTo (fe);
            foot.quadraticTo (P (bx + 10.0f + toeDir * 22.0f, 192), P (bx + 10.0f + toeDir * 24.0f, 196));
            foot.lineTo (P (bx + 10.0f - toeDir * 10.0f, 197));
            foot.closeSubPath();
            g.setColour (leather.darker (0.1f)); g.fillPath (foot);
            g.setColour (leatherDark); g.fillRect (R (bx + (side < 0 ? 14.0f : 0.0f), 193, 6, 5));     // heel
            g.setColour (leatherDark); g.drawRoundedRectangle (shaft, 2.0f * u, 1.0f * u); g.strokePath (foot, juce::PathStrokeType (1.0f * u));
            g.setColour (gold); g.drawLine (shaft.getX() + 3 * u, shaft.getY() + 5 * u, shaft.getRight() - 3 * u, shaft.getY() + 5 * u, 1.0f * u);   // stitching
            // spur: strap over the instep, shank off the heel, big silver star rowel
            const float heelX = bx + (side < 0 ? 20.0f : 0.0f);
            g.setColour (leatherDark);
            g.drawLine (P (bx, 186).x, P (bx, 186).y, P (bx + 20.0f, 188).x, P (bx + 20.0f, 188).y, 1.8f * u);
            g.setColour (juce::Colour (0xffc8c8cc));
            const auto shank0 = P (heelX, 191), shank1 = P (heelX - side * 9.0f, 189);
            g.drawLine (shank0.x, shank0.y, shank1.x, shank1.y, 1.6f * u);
            juce::Path rowel; rowel.addStar (shank1, 8, 1.6f * u, 5.2f * u);
            g.setColour (juce::Colour (0xffe6e6ea)); g.fillPath (rowel);
            g.setColour (juce::Colour (0xff6a6a72)); g.strokePath (rowel, juce::PathStrokeType (0.7f * u));
            g.fillEllipse (shank1.x - 1.2f * u, shank1.y - 1.2f * u, 2.4f * u, 2.4f * u);
        }
        // torso: plaid shirt
        auto torso = R (-28, 104, 56, 50);
        g.setColour (shirt); g.fillRoundedRectangle (torso, 10.0f * u);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (torso.toNearestInt());
            g.setColour (juce::Colour (0x55000000));
            for (float x = torso.getX(); x < torso.getRight(); x += 8.0f * u) g.fillRect (x, torso.getY(), 2.0f * u, torso.getHeight());
            for (float y = torso.getY(); y < torso.getBottom(); y += 8.0f * u) g.fillRect (torso.getX(), y, torso.getWidth(), 2.0f * u);
        }
        // leather vest + sheriff star
        for (float side : { -1.0f, 1.0f })
        {
            auto vest = R (side < 0 ? -28.0f : 9.0f, 106, 19, 44);
            g.setColour (leather); g.fillRoundedRectangle (vest, 6.0f * u);
            g.setColour (leatherDark); g.drawRoundedRectangle (vest, 6.0f * u, 1.0f * u);
        }
        juce::Path badge; badge.addStar (P (-18, 124), 5, 3.0f * u, 7.0f * u);
        g.setColour (gold); g.fillPath (badge);
        g.setColour (leatherDark); g.strokePath (badge, juce::PathStrokeType (0.8f * u));
        // belt + big buckle
        g.setColour (leatherDark); g.fillRect (R (-29, 147, 58, 8));
        auto buckle = R (-10, 144.5f, 20, 13);
        g.setColour (gold); g.fillEllipse (buckle);
        g.setColour (leatherDark); g.drawEllipse (buckle, 1.2f * u);
        g.drawEllipse (buckle.reduced (4.0f * u, 3.0f * u), 0.8f * u);
        // arms: hands on hips
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path arm;
            arm.startNewSubPath (P (side * 24, 112));
            arm.quadraticTo (P (side * 48, 124), P (side * 38, 140));
            arm.lineTo (P (side * 29, 146));
            g.setColour (shirt.darker (0.1f));
            g.strokePath (arm, juce::PathStrokeType (10.0f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (fur); g.fillEllipse (R (side * 29 - 6, 140, 12, 11));
            g.setColour (leatherDark); g.drawEllipse (R (side * 29 - 6, 140, 12, 11), 0.8f * u);
        }
        // bandana at the neck
        juce::Path band;
        band.startNewSubPath (P (-19, 101)); band.lineTo (P (19, 101)); band.lineTo (P (0, 124)); band.closeSubPath();
        g.setColour (juce::Colour (0xffc0392b)); g.fillPath (band);
        g.setColour (darkBrown); g.strokePath (band, juce::PathStrokeType (line * 0.6f));
        g.setColour (cream);
        g.fillEllipse (R (-8, 104, 3, 3)); g.fillEllipse (R (5, 105, 3, 3)); g.fillEllipse (R (-1, 112, 3, 3));
        // head with hat and mustache
        drawMouse (g, R (-62, -4, 124, 124), true);
    }

}

//==============================================================================
WesternLookAndFeel::WesternLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, parchment);
    setColour (juce::ComboBox::textColourId, darkBrown);
    setColour (juce::ComboBox::outlineColourId, darkBrown);
    setColour (juce::ComboBox::arrowColourId, terracotta);
    setColour (juce::PopupMenu::backgroundColourId, parchment);
    setColour (juce::PopupMenu::textColourId, darkBrown);
    setColour (juce::PopupMenu::headerTextColourId, terracotta);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, turquoise);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
    setColour (juce::TextEditor::textColourId, darkBrown);
    setColour (juce::TextEditor::outlineColourId, darkBrown);
    setColour (juce::TextEditor::focusedOutlineColourId, turquoise);
    setColour (juce::TextEditor::highlightColourId, turquoise.withAlpha (0.4f));
    setColour (juce::CaretComponent::caretColourId, darkBrown);
    setColour (juce::AlertWindow::backgroundColourId, parchment);
    setColour (juce::AlertWindow::textColourId, darkBrown);
    setColour (juce::AlertWindow::outlineColourId, darkBrown);
    setColour (juce::TextButton::buttonOnColourId, turquoise);
}

void WesternLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    // silver & turquoise concho knob
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (3.0f);
    const float outer = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const bool bipolar = s.getProperties()["bipolar"];
    const float from = bipolar ? (start + end) * 0.5f : start;
    const float ringT = juce::jmax (3.0f, outer * 0.08f);
    const float arcR = outer - ringT * 0.5f;

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0, start, end, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    g.setColour (darkBrown.withAlpha (0.75f));
    g.strokePath (track, juce::PathStrokeType (ringT, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (turquoise, bounds.getX(), bounds.getBottom(), sunset, bounds.getRight(), bounds.getY(), false));
    g.strokePath (value, juce::PathStrokeType (ringT, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float R = outer - ringT * 2.2f;
    // shadow
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (juce::Rectangle<float> (R * 2.1f, R * 2.1f).withCentre (c.translated (R * 0.06f, R * 0.12f)));

    // scalloped silver disc (rotates with the knob)
    juce::Path disc;
    disc.addEllipse (juce::Rectangle<float> (R * 1.8f, R * 1.8f).withCentre (c));
    const int scallops = 14;
    for (int i = 0; i < scallops; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / (float) scallops;
        disc.addEllipse (juce::Rectangle<float> (R * 0.36f, R * 0.36f).withCentre ({ c.x + std::sin (a) * R * 0.84f, c.y - std::cos (a) * R * 0.84f }));
    }
    disc.setUsingNonZeroWinding (true);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f7f7), c.x - R * 0.6f, c.y - R * 0.8f, juce::Colour (0xff7d7d84), c.x + R * 0.7f, c.y + R, false));
    g.fillPath (disc);
    g.setColour (juce::Colour (0xff55555c));
    g.strokePath (disc, juce::PathStrokeType (1.2f));

    // engraved dot ring
    g.setColour (juce::Colour (0xff6c6c74));
    for (int i = 0; i < 20; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / 20.0f;
        g.fillEllipse (juce::Rectangle<float> (R * 0.07f, R * 0.07f).withCentre ({ c.x + std::sin (a) * R * 0.66f, c.y - std::cos (a) * R * 0.66f }));
    }

    // turquoise stone with matrix veins
    auto stone = juce::Rectangle<float> (R * 0.92f, R * 0.92f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6fe0d2), stone.getX(), stone.getY(), juce::Colour (0xff17766d), stone.getRight(), stone.getBottom(), false));
    g.fillEllipse (stone);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addEllipse (stone);
        g.reduceClipRegion (clip);
        g.setColour (juce::Colour (0x66352218));
        juce::Path veins;
        veins.startNewSubPath (stone.getX(), c.y - R * 0.1f);
        veins.quadraticTo (c.x - R * 0.1f, c.y - R * 0.3f, c.x + R * 0.1f, c.y + R * 0.05f);
        veins.quadraticTo (c.x + R * 0.25f, c.y + R * 0.25f, stone.getRight(), c.y + R * 0.15f);
        veins.startNewSubPath (c.x - R * 0.2f, stone.getBottom());
        veins.quadraticTo (c.x - R * 0.15f, c.y + R * 0.15f, c.x + R * 0.05f, c.y + R * 0.08f);
        g.strokePath (veins, juce::PathStrokeType (juce::jmax (1.0f, R * 0.04f)), juce::AffineTransform::rotation (angle, c.x, c.y));
    }
    g.setColour (juce::Colour (0xff4a4a52));
    g.drawEllipse (stone, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.fillEllipse (stone.getX() + stone.getWidth() * 0.2f, stone.getY() + stone.getHeight() * 0.12f, stone.getWidth() * 0.35f, stone.getHeight() * 0.2f);

    // pointer: dark notch on the silver rim
    const juce::Point<float> p1 (c.x + std::sin (angle) * R * 0.50f, c.y - std::cos (angle) * R * 0.50f);
    const juce::Point<float> p2 (c.x + std::sin (angle) * R * 0.92f, c.y - std::cos (angle) * R * 0.92f);
    g.setColour (darkBrown);
    g.drawLine ({ p1, p2 }, juce::jmax (2.5f, R * 0.1f));
}

void WesternLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& label)
{
    if (label.isBeingEdited()) return;
    const bool valueBox = dynamic_cast<juce::Slider*> (label.getParentComponent()) != nullptr;
    auto r = label.getLocalBounds().toFloat();
    if (valueBox)
    {
        r = r.reduced (6.0f, 1.0f);
        g.setColour (darkBrown.withAlpha (0.55f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (cream);
        g.setFont (serif (13.0f));
    }
    else
    {
        const auto tc = label.findColour (juce::Label::textColourId);
        g.setColour (tc.getBrightness() < 0.5f ? juce::Colour (0xfff6e7c8).withAlpha (0.55f) : juce::Colours::black.withAlpha (0.4f));
        g.setFont (label.getFont());
        g.drawFittedText (label.getText(), r.translated (1, 1).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        g.setColour (tc);
    }
    g.drawFittedText (label.getText(), r.toNearestInt(), juce::Justification::centred, 1, 0.7f);
}

void WesternLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto style = b.getProperties()["style"].toString();
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();

    if (style == "inlay")
    {
        // mother-of-pearl / turquoise fret inlay when selected
        auto oval = r.reduced (4.0f, 6.0f);
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8ff0e4), oval.getX(), oval.getY(), juce::Colour (0xff1f8a80), oval.getRight(), oval.getBottom(), false));
            g.fillRoundedRectangle (oval, oval.getHeight() * 0.5f);
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawRoundedRectangle (oval, oval.getHeight() * 0.5f, 1.5f);
        }
        else
        {
            g.setColour (juce::Colour (0xffe9e0cf).withAlpha (over ? 0.35f : 0.18f));
            g.fillRoundedRectangle (oval, oval.getHeight() * 0.5f);
        }
        return;
    }
    if (style == "poster")
    {
        // WANTED poster pinned to the wall
        auto pr = r.reduced (4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (pr.translated (3, 5));
        g.setGradientFill (juce::ColourGradient (juce::Colour (on ? 0xfffbefd2 : 0xffe6d3a8).brighter (over ? 0.08f : 0.0f), pr.getX(), pr.getY(),
                                                 juce::Colour (on ? 0xffe9cf98 : 0xffc6a873), pr.getRight(), pr.getBottom(), false));
        g.fillRect (pr);
        g.setColour (juce::Colour (0x40603a18));               // aged corners
        g.fillEllipse (pr.getRight() - 22.0f, pr.getBottom() - 18.0f, 30.0f, 26.0f);
        g.fillEllipse (pr.getX() - 8.0f, pr.getY() - 6.0f, 22.0f, 18.0f);
        g.setColour (juce::Colour (0xff7a5a30)); g.drawRect (pr, 1.5f);
        g.setColour (on ? turquoise : juce::Colour (0xffb0b0b0));   // thumbtack
        g.fillEllipse (pr.getCentreX() - 5.0f, pr.getY() + 4.0f, 10.0f, 10.0f);
        g.setColour (darkBrown);
        auto w = posterText ("WANTED", 26.0f);
        const auto wb = w.getBounds();
        w.applyTransform (juce::AffineTransform::translation (pr.getCentreX() - wb.getCentreX(), pr.getY() + 18.0f - wb.getY()));
        g.fillPath (w);
        g.drawLine (pr.getX() + 12.0f, pr.getY() + 62.0f, pr.getRight() - 12.0f, pr.getY() + 62.0f, 1.2f);
        if (on)
        {
            // red "PICKED" stamp
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::rotation (-0.25f, pr.getCentreX(), pr.getBottom() - 30.0f));
            auto stamp = juce::Rectangle<float> (pr.getWidth() * 0.7f, 24.0f).withCentre ({ pr.getCentreX(), pr.getBottom() - 30.0f });
            g.setColour (juce::Colour (0xccb3261e)); g.drawRect (stamp, 2.5f);
            g.setFont (western (15.0f)); g.drawText ("PICKED", stamp, juce::Justification::centred);
        }
        return;
    }
    if (style == "bottle")
    {
        // whiskey bottle on the back-bar shelf; selected = full and glowing
        const float w = r.getWidth(), h = r.getHeight();
        juce::Path bottle;
        const float bx = r.getCentreX(), bodyW = w * 0.84f, neckW = w * 0.24f;
        const float top = r.getY() + 4.0f, neckBot = r.getY() + h * 0.36f, shoulder = r.getY() + h * 0.48f, bot = r.getBottom() - 4.0f;
        bottle.startNewSubPath (bx - neckW * 0.5f, top + 10.0f);
        bottle.lineTo (bx - neckW * 0.5f, neckBot);
        bottle.quadraticTo (bx - bodyW * 0.5f, neckBot + 6.0f, bx - bodyW * 0.5f, shoulder);
        bottle.lineTo (bx - bodyW * 0.5f, bot - 6.0f);
        bottle.quadraticTo (bx - bodyW * 0.5f, bot, bx - bodyW * 0.5f + 6.0f, bot);
        bottle.lineTo (bx + bodyW * 0.5f - 6.0f, bot);
        bottle.quadraticTo (bx + bodyW * 0.5f, bot, bx + bodyW * 0.5f, bot - 6.0f);
        bottle.lineTo (bx + bodyW * 0.5f, shoulder);
        bottle.quadraticTo (bx + bodyW * 0.5f, neckBot + 6.0f, bx + neckW * 0.5f, neckBot);
        bottle.lineTo (bx + neckW * 0.5f, top + 10.0f);
        bottle.closeSubPath();
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x66ffb347), bx, shoulder, juce::Colour (0x00ffb347), bx + w * 0.8f, shoulder, true));
            g.fillEllipse (bx - w * 0.8f, shoulder - w * 0.8f, w * 1.6f, w * 1.6f);   // glow
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillPath (bottle, juce::AffineTransform::translation (3, 3));
        g.setColour (on ? juce::Colour (0xcc8a4a12) : juce::Colour (0x8840583a).brighter (over ? 0.3f : 0.0f));
        g.fillPath (bottle);
        if (on)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (bottle);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe39a2e), bx, shoulder, juce::Colour (0xff9a4c0e), bx, bot, false));
            g.fillRect (r.getX(), shoulder + 4.0f, w, bot - shoulder);    // whiskey
        }
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRoundedRectangle (bx - bodyW * 0.42f, shoulder + 6.0f, 4.0f, (bot - shoulder) * 0.7f, 2.0f);   // glass glint
        g.setColour (juce::Colour (0xff1a0d06)); g.strokePath (bottle, juce::PathStrokeType (1.4f));
        g.setColour (juce::Colour (0xffb98a5a)); g.fillRoundedRectangle (bx - neckW * 0.55f, top, neckW * 1.1f, 12.0f, 3.0f);   // cork
        // paper label
        auto label = juce::Rectangle<float> (bodyW - 10.0f, h * 0.26f).withCentre ({ bx, shoulder + (bot - shoulder) * 0.52f });
        g.setColour (on ? juce::Colour (0xfff6e7c8) : juce::Colour (0xffd8c7a3)); g.fillRect (label);
        g.setColour (darkBrown); g.drawRect (label, 1.0f);
        return;
    }
    if (style == "pick")
    {
        // guitar pick: rounded triangle in celluloid
        juce::Path pick;
        const float w = r.getWidth(), h = r.getHeight();
        pick.startNewSubPath (r.getX() + w * 0.08f, r.getY() + h * 0.18f);
        pick.quadraticTo (r.getCentreX(), r.getY() - h * 0.12f, r.getRight() - w * 0.08f, r.getY() + h * 0.18f);
        pick.quadraticTo (r.getRight() + w * 0.02f, r.getY() + h * 0.45f, r.getRight() - w * 0.30f, r.getBottom() - h * 0.12f);
        pick.quadraticTo (r.getCentreX(), r.getBottom() + h * 0.06f, r.getX() + w * 0.30f, r.getBottom() - h * 0.12f);
        pick.quadraticTo (r.getX() - w * 0.02f, r.getY() + h * 0.45f, r.getX() + w * 0.08f, r.getY() + h * 0.18f);
        pick.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillPath (pick, juce::AffineTransform::translation (2.0f, 3.0f));
        if (on) g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6fe0d2), r.getX(), r.getY(), juce::Colour (0xff17766d), r.getRight(), r.getBottom(), false));
        else    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb86b2c).brighter (over ? 0.2f : 0.0f), r.getX(), r.getY(), juce::Colour (0xff4a2410), r.getRight(), r.getBottom(), false));
        g.fillPath (pick, juce::AffineTransform::translation (0.0f, down ? 1.0f : 0.0f));
        if (! on)
        {
            juce::Random rng (b.getButtonText().hashCode());   // tortoise-shell mottling
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (pick);
            for (int i = 0; i < 14; ++i)
            {
                g.setColour (juce::Colour (0xff2a1408).withAlpha (0.35f));
                g.fillEllipse (r.getX() + rng.nextFloat() * w, r.getY() + rng.nextFloat() * h, 6.0f + rng.nextFloat() * 14.0f, 4.0f + rng.nextFloat() * 8.0f);
            }
        }
        g.setColour (darkBrown);
        g.strokePath (pick, juce::PathStrokeType (1.6f));
        return;
    }

    // default: wooden sign; on = painted
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (2.0f, 3.0f), 5.0f);
    if (on)
        g.setGradientFill (juce::ColourGradient (b.findColour (juce::TextButton::buttonOnColourId).brighter (0.25f), 0, r.getY(), b.findColour (juce::TextButton::buttonOnColourId).darker (0.2f), 0, r.getBottom(), false));
    else
        g.setGradientFill (juce::ColourGradient ((over ? wood.brighter (0.2f) : wood), 0, r.getY(), woodDark, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r.translated (0, down ? 1.0f : 0.0f), 5.0f);
    g.setColour (juce::Colours::black.withAlpha (on ? 0.06f : 0.15f));
    for (float gy = r.getY() + 5.0f; gy < r.getBottom() - 3.0f; gy += 5.0f)
        g.drawLine (r.getX() + 6.0f, gy, r.getRight() - 6.0f, gy + 1.5f, 1.0f);
    g.setColour (juce::Colour (0xffcfcfcf));
    g.fillEllipse (r.getX() + 4.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
    g.fillEllipse (r.getRight() - 8.0f, r.getCentreY() - 2.0f, 4.0f, 4.0f);
    g.setColour (darkBrown);
    g.drawRoundedRectangle (r, 5.0f, 1.8f);
}

void WesternLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down)
{
    const auto style = b.getProperties()["style"].toString();
    if (style == "poster")
    {
        auto r = b.getLocalBounds().toFloat().reduced (12.0f).withTrimmedTop (62.0f).withTrimmedBottom (46.0f);
        g.setFont (western (17.0f));
        g.setColour (darkBrown);
        g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 2, 0.6f);
        return;
    }
    if (style == "bottle")
    {
        const float h = (float) b.getHeight();
        const float shoulder = h * 0.48f, bot = h - 4.0f;
        auto r = juce::Rectangle<float> ((float) b.getWidth() * 0.84f - 14.0f, h * 0.26f).withCentre ({ (float) b.getWidth() * 0.5f, shoulder + (bot - shoulder) * 0.52f });
        g.setFont (western (13.0f));
        g.setColour (darkBrown);
        g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 2, 0.5f);
        return;
    }
    auto r = b.getLocalBounds().reduced (style == "pick" ? 12 : 14, style == "pick" ? 8 : 2).translated (0, down ? 1 : 0);
    if (style == "pick") r = r.withTrimmedBottom (b.getHeight() / 6);
    const float size = style == "inlay" ? 14.0f : juce::jmin (16.0f, (float) b.getHeight() * 0.42f);
    g.setFont (western (size));
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawFittedText (b.getButtonText(), r.translated (1, 1), juce::Justification::centred, 2, 0.6f);
    g.setColour (style == "inlay" && ! b.getToggleState() ? juce::Colour (0xfff1e6d0) : (b.getToggleState() ? juce::Colours::white : cream));
    g.drawFittedText (b.getButtonText(), r, juce::Justification::centred, 2, 0.6f);
}

void WesternLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.5f);
    g.setColour (parchment); g.fillRoundedRectangle (r, 4.0f);
    g.setColour (darkBrown); g.drawRoundedRectangle (r, 4.0f, 2.0f);
    juce::Path arrow;
    const float ax = r.getRight() - 18.0f, ay = r.getCentreY();
    arrow.addTriangle (ax - 6.0f, ay - 3.0f, ax + 6.0f, ay - 3.0f, ax, ay + 5.0f);
    g.setColour (terracotta); g.fillPath (arrow);
}

void WesternLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (10, 1, box.getWidth() - 40, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setColour (juce::Label::textColourId, darkBrown);
}

juce::Font WesternLookAndFeel::getComboBoxFont (juce::ComboBox&)          { return serif (16.0f); }
juce::Font WesternLookAndFeel::getPopupMenuFont()                          { return serif (15.0f, false); }
juce::Font WesternLookAndFeel::getAlertWindowMessageFont()                 { return serif (15.0f, false); }
juce::Font WesternLookAndFeel::getAlertWindowTitleFont()                   { return western (20.0f); }
juce::Font WesternLookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return western (juce::jmin (16.0f, (float) h * 0.42f)); }

//==============================================================================
Knob::Knob (UnclePecosAudioProcessor& p, int paramIndex, const juce::String& title)
{
    const auto& s = spec (paramIndex);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 22);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("bipolar", s.kind == Kind::Db);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour (juce::Slider::textBoxTextColourId, cream);
    slider.setDoubleClickReturnValue (true, s.def);
    slider.setMouseDragSensitivity (200);
    addAndMakeVisible (slider);

    label.setText (title.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (western (15.0f));
    label.setColour (juce::Label::textColourId, cream);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, s.id, slider);
    slider.textFromValueFunction = [paramIndex] (double v) { return UnclePecosAudioProcessor::formatValue (paramIndex, (float) v); };
    slider.updateText();
}

void Knob::resized()
{
    auto r = getLocalBounds();
    if (labelRight)
    {
        label.setBounds (r.removeFromRight (r.getWidth() - r.getHeight() + 4));
        slider.setBounds (r);
    }
    else
    {
        label.setBounds (r.removeFromTop (22));
        slider.setBounds (r);
    }
}

//==============================================================================
ChoiceSigns::ChoiceSigns (UnclePecosAudioProcessor& p, int paramIndex, const juce::StringArray& labels, const juce::String& style, bool isVertical)
    : vertical (isVertical)
{
    auto* param = p.apvts.getParameter (spec (paramIndex).id);
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new juce::TextButton (labels[i]));
        b->getProperties().set ("style", style);
        b->onClick = [this, i] { if (attachment) attachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
    {
        const int idx = juce::roundToInt (v);
        for (int i = 0; i < buttons.size(); ++i) buttons[i]->setToggleState (i == idx, juce::dontSendNotification);
        if (onChange) onChange (idx);
    });
    attachment->sendInitialUpdate();
}

void ChoiceSigns::resized()
{
    auto r = getLocalBounds();
    const int n = juce::jmax (1, buttons.size());
    if (vertical)
    {
        const int h = r.getHeight() / n;
        for (auto* b : buttons) b->setBounds (r.removeFromTop (h).reduced (0, 3));
    }
    else
    {
        const int w = r.getWidth() / n;
        for (auto* b : buttons) b->setBounds (r.removeFromLeft (w).reduced (2, 0));
    }
}

//==============================================================================
UnclePecosAudioProcessorEditor::UnclePecosAudioProcessorEditor (UnclePecosAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      bodySigns (p, Body, { "DREADNOUGHT", "GRAND AUDITORIUM", "JUMBO", "ORCHESTRA MODEL", "PARLOR" }, "poster", false),
      pickupSigns (p, Pickup, { "SINGLE COIL", "HUMBUCKER", "P-90", "ACTIVE", }, "bottle", false)
{
    setLookAndFeel (&lnf);

    powerButton.setClickingTogglesState (true);
    powerButton.setColour (juce::TextButton::buttonOnColourId, terracotta);
    powerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, spec (Power).id, powerButton);
    addAndMakeVisible (powerButton);

    for (auto* b : { &prevButton, &nextButton, &saveButton, &saveAsButton, &deleteButton })
        addAndMakeVisible (*b);
    prevButton.onClick   = [this] { stepPreset (-1); };
    nextButton.onClick   = [this] { stepPreset (1); };
    saveButton.onClick   = [this]
    {
        const auto name = proc.presets.getCurrentName();
        if (name.isEmpty()) { savePresetAs(); return; }
        proc.presets.save (name);
        refreshPresetBox();
    };
    saveAsButton.onClick = [this] { savePresetAs(); };
    deleteButton.onClick = [this] { deletePreset(); };
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.presets.getCurrentIndex()) { proc.presets.load (idx); refreshPresetBox(); }
    };
    addAndMakeVisible (presetBox);
    refreshPresetBox();

    addAndMakeVisible (bodySigns);
    addAndMakeVisible (pickupSigns);
    bodySigns.onChange = [this] (int) { repaint(); };

    struct K { int id; const char* title; };
    const K list[] = { { BodyAmt, "Body" }, { MicPos, "Mic Position" }, { Strings, "Strings" }, { Piezo, "Piezo Blend" },
                       { Bass, "Bass" }, { Mid, "Mid" }, { Treble, "Treble" },
                       { Comp, "Comp" }, { Room, "Room" }, { Width, "Width" },
                       { Mix, "Mix" }, { OutGain, "Output" } };
    for (auto& k : list)
    {
        knobs.push_back (std::make_unique<Knob> (p, k.id, k.title));
        addAndMakeVisible (*knobs.back());
    }

    setSize (1240, 880);
    startTimerHz (15);
}

UnclePecosAudioProcessorEditor::~UnclePecosAudioProcessorEditor()
{
    stopTimer();
    dialog.reset();
    setLookAndFeel (nullptr);
}

void UnclePecosAudioProcessorEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    const auto& names = proc.presets.getNames();
    const int numFactory = (int) factoryPresets().size();
    presetBox.addSectionHeading ("FACTORY");
    for (int i = 0; i < names.size(); ++i)
    {
        if (i == numFactory) presetBox.addSectionHeading ("MY PRESETS");
        auto text = names[i];
        if (i < numFactory && proc.presets.hasUserFile (text)) text += "  [edited]";
        presetBox.addItem (text, i + 1);
    }
    presetBox.setSelectedId (proc.presets.getCurrentIndex() + 1, juce::dontSendNotification);
    if (proc.presets.getCurrentIndex() < 0) presetBox.setText ("(unsaved)", juce::dontSendNotification);
}

void UnclePecosAudioProcessorEditor::stepPreset (int delta)
{
    const int n = proc.presets.getNames().size();
    if (n == 0) return;
    proc.presets.load ((juce::jmax (0, proc.presets.getCurrentIndex()) + delta + n) % n);
    refreshPresetBox();
}

void UnclePecosAudioProcessorEditor::savePresetAs()
{
    dialog = std::make_unique<juce::AlertWindow> ("Save Preset As", "What'll we call this one, partner?", juce::MessageBoxIconType::NoIcon, this);
    dialog->setLookAndFeel (&lnf);
    dialog->addTextEditor ("name", proc.presets.getCurrentName());
    dialog->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<UnclePecosAudioProcessorEditor> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1 && dialog != nullptr)
        {
            const auto name = dialog->getTextEditorContents ("name").trim();
            if (name.isNotEmpty()) proc.presets.save (name);
            refreshPresetBox();
        }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->dialog.reset(); });
    }), false);
}

void UnclePecosAudioProcessorEditor::deletePreset()
{
    const auto name = proc.presets.getCurrentName();
    const bool user = proc.presets.hasUserFile (name);
    const bool factory = proc.presets.isFactory (name);
    if (! user)
    {
        dialog = std::make_unique<juce::AlertWindow> ("Whoa there!", factory ? "Factory presets can't be deleted.\n(If you edit and save one, DELETE puts the original back.)"
                                                                             : "Nothing to delete.", juce::MessageBoxIconType::NoIcon, this);
        dialog->setLookAndFeel (&lnf);
        dialog->addButton ("OK", 0, juce::KeyPress (juce::KeyPress::returnKey));
    }
    else
    {
        const auto msg = factory ? "Reset \"" + name + "\" to the factory version?\nYour edits will be lost."
                                 : "Delete your preset \"" + name + "\"?\nThis can't be undone.";
        dialog = std::make_unique<juce::AlertWindow> (factory ? "Reset Preset" : "Delete Preset", msg, juce::MessageBoxIconType::NoIcon, this);
        dialog->setLookAndFeel (&lnf);
        dialog->addButton (factory ? "RESET" : "DELETE", 1, juce::KeyPress (juce::KeyPress::returnKey));
        dialog->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    }
    juce::Component::SafePointer<UnclePecosAudioProcessorEditor> safe (this);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe, name] (int result)
    {
        if (safe == nullptr) return;
        if (result == 1) { proc.presets.remove (name); refreshPresetBox(); }
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->dialog.reset(); });
    }), false);
}

void UnclePecosAudioProcessorEditor::timerCallback()
{
    powerButton.setButtonText (proc.apvts.getRawParameterValue (spec (Power).id)->load() > 0.5f ? "OPEN" : "CLOSED");
    if (presetBox.getSelectedId() != proc.presets.getCurrentIndex() + 1) refreshPresetBox();
    const bool dirty = proc.presets.isDirty();
    if (dirty != lastDirty) { lastDirty = dirty; repaint (presetArea); }
    const int body = juce::roundToInt (proc.apvts.getRawParameterValue (spec (Body).id)->load());
    if (body != lastBody) { lastBody = body; repaint(); }
}

void UnclePecosAudioProcessorEditor::buildSaloonImage()
{
    const int W = getWidth(), H = getHeight();
    saloon = juce::Image (juce::Image::RGB, W, H, true);
    juce::Graphics g (saloon);
    juce::Random rng (1881);

    // ---- plank wall
    float x = 0.0f;
    while (x < (float) W)
    {
        const float pw = 54.0f + rng.nextFloat() * 26.0f;
        const auto base = juce::Colour (0xff6e3f1f).withBrightness (0.30f + rng.nextFloat() * 0.10f);
        g.setGradientFill (juce::ColourGradient (base.brighter (0.15f), x, 0, base.darker (0.25f), x + pw, 0, false));
        g.fillRect (x, 0.0f, pw, (float) H);
        for (int i = 0; i < 14; ++i)   // grain
        {
            g.setColour (juce::Colours::black.withAlpha (0.08f + rng.nextFloat() * 0.1f));
            const float gx = x + 4.0f + rng.nextFloat() * (pw - 8.0f);
            juce::Path grain; grain.startNewSubPath (gx, 0.0f);
            grain.cubicTo (gx + rng.nextFloat() * 6.0f - 3.0f, (float) H * 0.33f, gx + rng.nextFloat() * 6.0f - 3.0f, (float) H * 0.66f, gx + rng.nextFloat() * 4.0f - 2.0f, (float) H);
            g.strokePath (grain, juce::PathStrokeType (0.7f + rng.nextFloat()));
        }
        if (rng.nextFloat() < 0.5f)   // knot
        {
            const float ky = 40.0f + rng.nextFloat() * ((float) H - 80.0f);
            g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillEllipse (x + pw * 0.4f, ky, 10.0f, 16.0f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRect (x + pw - 2.0f, 0.0f, 2.0f, (float) H);   // gap
        g.setColour (juce::Colour (0xff3a3a3e));
        for (float ny : { 60.0f, 300.0f, 520.0f })
            g.fillEllipse (x + pw * 0.5f - 2.5f, ny + rng.nextFloat() * 10.0f, 5.0f, 5.0f);
        x += pw;
    }
    // ceiling beam
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a2a14), 0, 0, juce::Colour (0xff24130a), 0, 34, false));
    g.fillRect (0, 0, W, 34);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (0, 34, W, 3);

    // warm lamp light
    for (float lx : { 150.0f, (float) W - 150.0f })
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x66ffb347), lx, 130.0f, juce::Colour (0x00ffb347), lx + 360.0f, 130.0f, true));
        g.fillEllipse (lx - 360.0f, 130.0f - 360.0f, 720.0f, 720.0f);
        // oil lamp on a wall bracket
        g.setColour (juce::Colour (0xff2a2a2e)); g.fillRect (lx - 2.0f, 120.0f, 4.0f, 60.0f); g.fillRect (lx - 22.0f, 176.0f, 44.0f, 5.0f);
        g.setColour (juce::Colour (0xffb8862f)); g.fillRoundedRectangle (lx - 14.0f, 150.0f, 28.0f, 26.0f, 6.0f);    // brass font
        juce::Path chimney;
        chimney.startNewSubPath (lx - 7.0f, 150.0f); chimney.quadraticTo (lx - 18.0f, 125.0f, lx - 6.0f, 98.0f);
        chimney.lineTo (lx + 6.0f, 98.0f); chimney.quadraticTo (lx + 18.0f, 125.0f, lx + 7.0f, 150.0f); chimney.closeSubPath();
        g.setColour (juce::Colour (0x88fff2c4)); g.fillPath (chimney);
        g.setColour (juce::Colour (0xffffc75a)); g.fillEllipse (lx - 5.0f, 118.0f, 10.0f, 20.0f);       // flame
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.fillEllipse (lx - 2.0f, 124.0f, 4.0f, 9.0f);
        g.setColour (juce::Colour (0xff1a0d06)); g.strokePath (chimney, juce::PathStrokeType (1.0f));
    }

    // longhorn skull over the sign
    {
        const float sx = (float) W * 0.5f, sy = 54.0f;
        juce::Path horns;
        horns.startNewSubPath (sx - 16.0f, sy);
        horns.cubicTo (sx - 70.0f, sy - 6.0f, sx - 120.0f, sy + 6.0f, sx - 150.0f, sy - 22.0f);
        horns.cubicTo (sx - 118.0f, sy + 14.0f, sx - 66.0f, sy + 10.0f, sx - 14.0f, sy + 10.0f);
        horns.closeSubPath();
        horns.addPath (horns, juce::AffineTransform::scale (-1.0f, 1.0f, sx, 0.0f));
        g.setColour (juce::Colour (0xffe9e0c8)); g.fillPath (horns);
        g.setColour (juce::Colour (0xff3b2416)); g.strokePath (horns, juce::PathStrokeType (1.5f));
        juce::Path skull;
        skull.addRoundedRectangle (sx - 18.0f, sy - 12.0f, 36.0f, 30.0f, 10.0f);
        skull.addRoundedRectangle (sx - 10.0f, sy + 10.0f, 20.0f, 26.0f, 8.0f);
        skull.setUsingNonZeroWinding (true);
        g.setColour (juce::Colour (0xfff1ead6)); g.fillPath (skull);
        g.setColour (juce::Colour (0xff3b2416)); g.strokePath (skull, juce::PathStrokeType (1.5f));
        g.fillEllipse (sx - 12.0f, sy - 2.0f, 8.0f, 9.0f); g.fillEllipse (sx + 4.0f, sy - 2.0f, 8.0f, 9.0f);
        g.fillEllipse (sx - 5.0f, sy + 26.0f, 3.0f, 4.0f); g.fillEllipse (sx + 2.0f, sy + 26.0f, 3.0f, 4.0f);
    }

    // back-bar shelf for the bottles
    {
        auto sh = shelfArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (sh.getX() + 4.0f, sh.getBottom() + 2.0f, sh.getWidth(), 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a5530), 0, sh.getBottom() - 4.0f, juce::Colour (0xff4a2a14), 0, sh.getBottom() + 12.0f, false));
        g.fillRect (sh.getX(), sh.getBottom() - 4.0f, sh.getWidth(), 14.0f);
        g.setColour (juce::Colour (0xff2a2a2e));
        g.fillRect (sh.getX() + 20.0f, sh.getBottom() + 10.0f, 6.0f, 22.0f);
        g.fillRect (sh.getRight() - 26.0f, sh.getBottom() + 10.0f, 6.0f, 22.0f);
        g.setFont (western (14.0f)); g.setColour (cream);
        g.drawText ("YOUR PICKUP", sh.withHeight (20.0f).translated (0, -22.0f), juce::Justification::centred);
    }
    g.setFont (western (14.0f)); g.setColour (cream);
    g.drawText ("PICK YOUR GUITAR BODY", bodySigns.getBounds().toFloat().withHeight (20.0f).translated (0, -22.0f), juce::Justification::centred);

    // ---- bar counter: top with brass rail, carved front panels
    auto top = barTop.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRect (0.0f, top.getY() - 6.0f, (float) W, 10.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9a6233), 0, top.getY(), juce::Colour (0xff5a3018), 0, top.getBottom(), false));
    g.fillRect (0.0f, top.getY(), (float) W, top.getHeight());
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRect (0.0f, top.getY() + 3.0f, (float) W, 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3e2213), 0, top.getBottom(), juce::Colour (0xff1c0e06), 0, (float) H, false));
    g.fillRect (0.0f, top.getBottom(), (float) W, (float) H - top.getBottom());
    // brass foot rail
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2d27a), 0, (float) H - 26.0f, juce::Colour (0xff8a6420), 0, (float) H - 12.0f, false));
    g.fillRoundedRectangle (0.0f, (float) H - 26.0f, (float) W, 14.0f, 7.0f);
    for (float bx = 80.0f; bx < (float) W; bx += 240.0f)
    {
        g.setColour (juce::Colour (0xffb08a3a)); g.fillRect (bx, (float) H - 14.0f, 8.0f, 14.0f);
    }
    // carved panels behind each knob group, brass name plates
    auto panel = [&] (juce::Rectangle<int> rr, const juce::String& title)
    {
        auto pr = rr.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (pr.translated (0, 3), 6.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a3018), pr.getX(), pr.getY(), juce::Colour (0xff2e170a), pr.getRight(), pr.getBottom(), false));
        g.fillRoundedRectangle (pr, 6.0f);
        g.setColour (juce::Colour (0xff7a4a26)); g.drawRoundedRectangle (pr.reduced (6.0f), 4.0f, 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (pr, 6.0f, 2.0f);
        g.setFont (western (14.0f));
        const float tw = (float) juce::GlyphArrangement::getStringWidthInt (western (14.0f), title) + 30.0f;
        auto plate = juce::Rectangle<float> (tw, 22.0f).withCentre ({ pr.getCentreX(), pr.getY() });
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2d27a), 0, plate.getY(), juce::Colour (0xff9a7228), 0, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (darkBrown); g.drawRoundedRectangle (plate, 4.0f, 1.2f);
        g.drawText (title, plate, juce::Justification::centred);
    };
    panel (guitarPanel, "THE GUITAR");
    panel (tonePanel, "TONE");
    panel (saloonPanel, "THE SALOON");
    panel (outPanel, "OUTPUT");

    // hanging title sign (chains) with Uncle Pecos beside it
    {
        auto sg = signArea.toFloat();
        g.setColour (juce::Colour (0xff6a6a70));
        for (float cx : { sg.getX() + 40.0f, sg.getRight() - 40.0f })
            for (float cy = 34.0f; cy < sg.getY(); cy += 9.0f) g.drawEllipse (cx - 3.0f, cy, 6.0f, 9.0f, 1.6f);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (sg.translated (5, 8), 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9b98a), sg.getX(), sg.getY(), juce::Colour (0xffa9814f), sg.getRight(), sg.getBottom(), false));
        g.fillRoundedRectangle (sg, 8.0f);
        g.setColour (juce::Colour (0x30603a18));
        for (float gy = sg.getY() + 8.0f; gy < sg.getBottom(); gy += 7.0f) g.drawLine (sg.getX() + 8, gy, sg.getRight() - 8, gy + 1.0f, 1.0f);
        g.setColour (darkBrown); g.drawRoundedRectangle (sg, 8.0f, 3.0f);
        g.drawRoundedRectangle (sg.reduced (7.0f), 5.0f, 1.2f);
    }
    {
        const float titleW = posterText ("UNCLE PECOS", 64.0f).getBounds().getWidth();
        const float groupW = 150.0f + 16.0f + titleW + 40.0f;
        drawMouseFull (g, { (float) W * 0.5f - groupW * 0.5f - 6.0f, 46.0f, 150.0f, 190.0f });
    }
}

void UnclePecosAudioProcessorEditor::paint (juce::Graphics& g)
{
    const int W = getWidth();
    if (saloon.isNull() || saloon.getWidth() != getWidth() || saloon.getHeight() != getHeight()) buildSaloonImage();
    g.drawImageAt (saloon, 0, 0);

    // title on the hanging sign
    {
        auto t = posterText ("UNCLE PECOS", 64.0f);
        const auto tb = t.getBounds();
        auto sg = signArea.toFloat();
        t.applyTransform (juce::AffineTransform::translation (sg.getCentreX() - tb.getCentreX(), sg.getY() + 18.0f - tb.getY()));
        drawPosterTitle (g, t, darkBrown, juce::Colour (0xffe8b53b), 6.0f);
        g.setFont (western (15.0f));
        g.setColour (darkBrown);
        g.drawText ("ACOUSTIC GUITAR SIMULATOR", sg.withTrimmedTop (sg.getHeight() - 32.0f).withHeight (22.0f), juce::Justification::centred);
        juce::ignoreUnused (W);
    }

    // chalkboard: today's special (presets)
    {
        auto cb = presetArea.toFloat().expanded (16.0f, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (cb.translated (4, 6));
        g.setColour (juce::Colour (0xff8a5530)); g.fillRect (cb.expanded (6.0f));
        g.setColour (juce::Colour (0xff1f2a22)); g.fillRect (cb);
        juce::Random rng (5);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int i = 0; i < 30; ++i) g.drawLine (cb.getX() + rng.nextFloat() * cb.getWidth(), cb.getY() + rng.nextFloat() * cb.getHeight(), cb.getX() + rng.nextFloat() * cb.getWidth(), cb.getY() + rng.nextFloat() * cb.getHeight(), 3.0f);
        g.setFont (western (15.0f)); g.setColour (juce::Colour (0xffece7da));
        g.drawText ("TODAY'S SPECIAL:", presetArea.withWidth (150), juce::Justification::centredLeft);
        if (proc.presets.isDirty()) { g.setColour (juce::Colour (0xffffd56b)); g.drawText ("*", presetArea.withTrimmedLeft (presetArea.getWidth() - 12), juce::Justification::centred); }
    }

    // body description under the posters
    const int body = juce::jlimit (0, 4, juce::roundToInt (proc.apvts.getRawParameterValue (spec (Body).id)->load()));
    {
        auto br = blurbArea.toFloat();
        g.setColour (juce::Colour (0xccf3e2c0)); g.fillRoundedRectangle (br, 4.0f);
        g.setColour (darkBrown); g.drawRoundedRectangle (br, 4.0f, 1.5f);
        g.setFont (serif (15.0f, false));
        g.drawText (bodyBlurb (body), br, juce::Justification::centred);
    }
}

void UnclePecosAudioProcessorEditor::resized()
{
    const int W = getWidth(), H = getHeight();
    saloon = {};
    powerButton.setBounds (W - 140, 54, 118, 46);

    // centred title sign (mouse stands to its left)
    const float titleW = posterText ("UNCLE PECOS", 64.0f).getBounds().getWidth();
    const int signW = (int) titleW + 60;
    const int groupW = 150 + 16 + signW;
    signArea = juce::Rectangle<int> (W / 2 - groupW / 2 + 166, 70, signW, 130);

    presetArea = juce::Rectangle<int> (0, 0, 900, 34).withCentre ({ W / 2, 256 });
    {
        auto pr = presetArea.withTrimmedLeft (156).withTrimmedRight (14);
        prevButton.setBounds (pr.removeFromLeft (40));
        pr.removeFromLeft (6);
        presetBox.setBounds (pr.removeFromLeft (300).reduced (0, 2));
        pr.removeFromLeft (6);
        nextButton.setBounds (pr.removeFromLeft (40));
        pr.removeFromLeft (14);
        saveButton.setBounds (pr.removeFromLeft (84));
        pr.removeFromLeft (6);
        saveAsButton.setBounds (pr.removeFromLeft (104));
        pr.removeFromLeft (6);
        deleteButton.setBounds (pr.removeFromLeft (100));
    }

    // wall: wanted posters (body) + shelf of bottles (pickup)
    bodySigns.setBounds (24, 318, 760, 196);
    blurbArea = juce::Rectangle<int> (60, 522, 690, 30);
    shelfArea = juce::Rectangle<int> (816, 318, 400, 210);
    pickupSigns.setBounds (shelfArea.reduced (6, 0).withTrimmedBottom (6));

    // bar counter + knob panels
    barTop = juce::Rectangle<int> (0, 574, W, 30);
    auto front = juce::Rectangle<int> (0, 604, W, H - 604 - 30).reduced (20, 22);
    const int gap = 14, colW = (front.getWidth() - gap * 3 - 24 * 4) / 12;
    auto place = [&] (juce::Rectangle<int>& panelR, int first, int count)
    {
        panelR = front.removeFromLeft (colW * count + 24);
        front.removeFromLeft (gap);
        auto in = panelR.reduced (12, 0).withTrimmedTop (18).withTrimmedBottom (8);
        for (int i = 0; i < count; ++i)
        {
            auto* k = knobs[(size_t) (first + i)].get();
            k->setLabelAtRight (false);
            k->setBounds (in.removeFromLeft (colW).reduced (2, 0));
        }
    };
    place (guitarPanel, 0, 4);
    place (tonePanel, 4, 3);
    place (saloonPanel, 7, 3);
    place (outPanel, 10, 2);
}
