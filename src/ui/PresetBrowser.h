#pragma once
// Preset browser (1.1): opens over the main area from the preset name.
//   [ search............ ]  [* Favorites]                      [Save As] [Folder] [X]
//   Categories          | Presets (click to hear, double-click to hear and close)
//   All                 | * Glass Harmonica                     Glass & Crystal
//   Favorites           |   Bell Tower                          Metal & Bells
//   ...                 |
//   ------------------------------------------------------------------------------
//   description of the highlighted preset
// Type to search names, categories and descriptions. Up / Down step through the
// results and load each one; Enter or Escape closes. The star marks a favorite.

#include "VesselLookAndFeel.h"
#include "../PluginProcessor.h"

namespace vessel
{

class PresetBrowser : public juce::Component, private juce::ChangeListener, private juce::TextEditor::Listener
{
public:
    std::function<void()> onClose, onSaveAs;

    explicit PresetBrowser (VesselProcessor& p) : presets (p.presets), list (*this)
    {
        search.setTextToShowWhenEmpty ("Search presets", theme::textFaint);
        search.setFont (theme::font (15.0f));
        search.setColour (juce::TextEditor::backgroundColourId, theme::screen);
        search.setColour (juce::TextEditor::outlineColourId, theme::edge);
        search.setColour (juce::TextEditor::focusedOutlineColourId, theme::aqua);
        search.setColour (juce::TextEditor::textColourId, theme::text);
        search.setIndents (10, 7);
        search.addListener (this);
        search.setWantsKeyboardFocus (true);
        addAndMakeVisible (search);

        for (auto* b : { &favOnly, &saveAs, &folder, &close })
        {
            addAndMakeVisible (b);
            b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        favOnly.setClickingTogglesState (true);
        favOnly.onClick = [this] { rebuild(); };
        favOnly.setTooltip ("Show only your favorites");
        saveAs.onClick = [this] { if (onSaveAs) onSaveAs(); };
        folder.onClick = [] { auto f = PresetManager::getUserPresetFolder(); f.createDirectory(); f.startAsProcess(); };
        close.onClick = [this] { if (onClose) onClose(); };
        saveAs.setTooltip ("Save the current sound as a preset");
        folder.setTooltip ("Open the folder with your presets");
        close.setTooltip ("Close the browser (Escape)");

        viewport.setViewedComponent (&list, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);
        presets.addChangeListener (this);
        setWantsKeyboardFocus (true);
    }

    ~PresetBrowser() override { presets.removeChangeListener (this); }

    // Called when the browser opens.
    void open()
    {
        presets.refreshUserPresets();
        rebuild();
        scrollToCurrent();
        search.grabKeyboardFocus();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (theme::chassisBot.withAlpha (0.97f));
        drawPanel (g, getLocalBounds().toFloat().reduced (1.0f), theme::aqua);

        // Categories.
        theme::legend (g, "Categories", catArea.toFloat().removeFromTop (20.0f), theme::textDim, 11.0f, juce::Justification::centredLeft);
        for (int i = 0; i < categories.size(); ++i)
        {
            auto r = catRow (i);
            const bool sel = categories[i] == category;
            if (sel)
            {
                g.setColour (theme::aqua.withAlpha (0.22f));
                g.fillRoundedRectangle (r, 4.0f);
            }
            else if (i == hoverCat)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (r, 4.0f);
            }
            g.setColour (sel ? theme::text : theme::textDim);
            g.setFont (theme::font (14.0f, sel));
            g.drawText (categories[i], r.reduced (10.0f, 0.0f), juce::Justification::centredLeft, true);
        }

        // Description of the highlighted preset.
        auto info = infoArea.toFloat();
        g.setColour (theme::screen);
        g.fillRoundedRectangle (info, 5.0f);
        g.setColour (theme::edge);
        g.drawRoundedRectangle (info.reduced (0.5f), 5.0f, 1.0f);
        const auto& entries = presets.getEntries();
        const int e = highlighted >= 0 && highlighted < (int) shown.size() ? shown[(size_t) highlighted] : presets.getCurrentIndex();
        if (juce::isPositiveAndBelow (e, entries.size()))
        {
            auto ir = info.reduced (14.0f, 6.0f);
            theme::legend (g, entries[e].category, ir.removeFromTop (16.0f), theme::aqua, 10.0f, juce::Justification::centredLeft);
            g.setColour (theme::text);
            g.setFont (theme::font (14.0f));
            g.drawFittedText (entries[e].name + ":  " + entries[e].description, ir.toNearestInt(), juce::Justification::centredLeft, 2);
        }
        g.setColour (theme::textFaint);
        g.setFont (theme::font (12.0f));
        g.drawText (juce::String ((int) shown.size()) + (shown.size() == 1 ? " preset" : " presets"),
                    countArea, juce::Justification::centredRight, false);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (18, 14);
        auto top = r.removeFromTop (36);
        close.setBounds (top.removeFromRight (40));
        top.removeFromRight (8);
        folder.setBounds (top.removeFromRight (90));
        top.removeFromRight (6);
        saveAs.setBounds (top.removeFromRight (100));
        top.removeFromRight (14);
        favOnly.setBounds (top.removeFromRight (120));
        top.removeFromRight (10);
        countArea = top.removeFromRight (90);
        search.setBounds (top);
        r.removeFromTop (12);
        infoArea = r.removeFromBottom (58);
        r.removeFromBottom (10);
        catArea = r.removeFromLeft (220);
        r.removeFromLeft (14);
        viewport.setBounds (r);
        list.setSize (r.getWidth() - 10, juce::jmax (r.getHeight(), (int) shown.size() * kRowH));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int h = -1;
        for (int i = 0; i < categories.size(); ++i) if (catRow (i).contains (e.position)) h = i;
        if (h != hoverCat) { hoverCat = h; repaint (catArea); }
    }
    void mouseExit (const juce::MouseEvent&) override { hoverCat = -1; repaint (catArea); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < categories.size(); ++i)
            if (catRow (i).contains (e.position)) { category = categories[i]; rebuild(); return; }
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey || k == juce::KeyPress::returnKey) { if (onClose) onClose(); return true; }
        if (k == juce::KeyPress::downKey || k == juce::KeyPress::upKey)
        {
            if (shown.empty()) return true;
            const int dir = k == juce::KeyPress::downKey ? 1 : -1;
            const int next = juce::jlimit (0, (int) shown.size() - 1, (highlighted < 0 ? (dir > 0 ? -1 : 0) : highlighted) + dir);
            choose (next, false);
            return true;
        }
        return false;
    }

private:
    static constexpr int kRowH = 30;

    // The scrolling list of presets.
    class List : public juce::Component
    {
    public:
        explicit List (PresetBrowser& o) : owner (o) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            const auto& entries = owner.presets.getEntries();
            const int current = owner.presets.getCurrentIndex();
            const auto currentName = owner.presets.getCurrentName();
            for (int row = 0; row < (int) owner.shown.size(); ++row)
            {
                const int e = owner.shown[(size_t) row];
                auto r = juce::Rectangle<float> (0.0f, (float) (row * kRowH), (float) getWidth(), (float) kRowH).reduced (0.0f, 1.0f);
                const bool isCurrent = e == current && entries[e].name == currentName;
                if (isCurrent || row == owner.highlighted)
                {
                    g.setColour (isCurrent ? theme::aqua.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.06f));
                    g.fillRoundedRectangle (r, 4.0f);
                }
                else if (row == hover)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.04f));
                    g.fillRoundedRectangle (r, 4.0f);
                }
                const bool fav = owner.presets.isFavorite (entries.getReference (e));
                drawStar (g, starBounds (row), fav);
                g.setColour (isCurrent ? theme::text : theme::text.withAlpha (0.88f));
                g.setFont (theme::font (15.0f, isCurrent));
                auto text = r.withTrimmedLeft (36.0f).reduced (4.0f, 0.0f);
                g.drawText (entries[e].name, text, juce::Justification::centredLeft, true);
                g.setColour (theme::textFaint);
                g.setFont (theme::font (12.0f));
                g.drawText (entries[e].category, text, juce::Justification::centredRight, true);
            }
            if (owner.shown.empty())
            {
                g.setColour (theme::textDim);
                g.setFont (theme::font (14.0f));
                g.drawText (owner.favOnly.getToggleState() ? "No favorites here yet: click a star to add one."
                                                          : "No preset matches your search.",
                            getLocalBounds().withHeight (60), juce::Justification::centred, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (rowAt (e.position.y)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int row = rowAt (e.position.y);
            if (row < 0) return;
            if (starBounds (row).expanded (6.0f).contains (e.position))
            {
                owner.presets.toggleFavorite (owner.presets.getEntries().getReference (owner.shown[(size_t) row]));
                if (owner.favOnly.getToggleState() || owner.category == "Favorites") owner.rebuild();
                repaint();
                return;
            }
            owner.choose (row, false);
        }
        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            const int row = rowAt (e.position.y);
            if (row >= 0 && ! starBounds (row).expanded (6.0f).contains (e.position) && owner.onClose) owner.onClose();
        }

    private:
        int rowAt (float y) const { const int r = (int) (y / (float) kRowH); return r >= 0 && r < (int) owner.shown.size() ? r : -1; }
        static juce::Rectangle<float> starBounds (int row) { return { 8.0f, (float) (row * kRowH) + 7.0f, 16.0f, 16.0f }; }
        void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
        static void drawStar (juce::Graphics& g, juce::Rectangle<float> r, bool filled)
        {
            juce::Path star;
            star.addStar (r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.5f, 0.0f);
            if (filled) { g.setColour (theme::shatter); g.fillPath (star); }
            else        { g.setColour (theme::textFaint); g.strokePath (star, juce::PathStrokeType (1.2f)); }
        }
        PresetBrowser& owner;
        int hover = -1;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override { if (isVisible()) { list.repaint(); repaint(); } }
    void textEditorTextChanged (juce::TextEditor&) override { rebuild(); }
    void textEditorReturnKeyPressed (juce::TextEditor&) override { if (! shown.empty()) choose (0, false); if (onClose) onClose(); }
    void textEditorEscapeKeyPressed (juce::TextEditor&) override { if (onClose) onClose(); }

    juce::Rectangle<float> catRow (int i) const
    {
        return { (float) catArea.getX(), (float) catArea.getY() + 24.0f + 28.0f * (float) i, (float) catArea.getWidth(), 26.0f };
    }

    void rebuild()
    {
        const auto& entries = presets.getEntries();
        categories = { "All", "Favorites" };
        for (const auto& e : entries) if (! categories.contains (e.category)) categories.add (e.category);
        if (! categories.contains (category)) category = "All";

        const auto words = juce::StringArray::fromTokens (search.getText().trim(), " ", "");
        shown.clear();
        for (int i = 0; i < entries.size(); ++i)
        {
            const auto& e = entries.getReference (i);
            const bool fav = presets.isFavorite (e);
            if ((favOnly.getToggleState() || category == "Favorites") && ! fav) continue;
            if (category != "All" && category != "Favorites" && e.category != category) continue;
            bool match = true;
            for (const auto& w : words)
                if (! (e.name.containsIgnoreCase (w) || e.category.containsIgnoreCase (w) || e.description.containsIgnoreCase (w)))
                    { match = false; break; }
            if (match) shown.push_back (i);
        }
        highlighted = -1;
        for (int row = 0; row < (int) shown.size(); ++row)
            if (shown[(size_t) row] == presets.getCurrentIndex()) highlighted = row;
        resized();
        list.repaint();
        repaint();
    }

    void choose (int row, bool closeAfter)
    {
        if (row < 0 || row >= (int) shown.size()) return;
        highlighted = row;
        presets.load (shown[(size_t) row]);
        viewport.setViewPosition (0, juce::jlimit (0, juce::jmax (0, list.getHeight() - viewport.getHeight()),
                                                  juce::jmin (viewport.getViewPositionY(), row * kRowH)));
        if (row * kRowH + kRowH > viewport.getViewPositionY() + viewport.getHeight())
            viewport.setViewPosition (0, row * kRowH + kRowH - viewport.getHeight());
        list.repaint();
        repaint();
        if (closeAfter && onClose) onClose();
    }

    void scrollToCurrent()
    {
        if (highlighted >= 0) viewport.setViewPosition (0, juce::jmax (0, highlighted * kRowH - viewport.getHeight() / 3));
    }

    PresetManager& presets;
    juce::TextEditor search;
    juce::TextButton favOnly { "FAVORITES" }, saveAs { "SAVE AS" }, folder { "FOLDER" }, close { "X" };
    juce::Viewport viewport;
    List list;
    juce::StringArray categories;
    juce::String category { "All" };
    std::vector<int> shown;
    int highlighted = -1, hoverCat = -1;
    juce::Rectangle<int> catArea, infoArea, countArea;
};

} // namespace vessel
