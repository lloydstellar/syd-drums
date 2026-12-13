// The preset browser: KITS and SOUNDS on one sheet that covers the page below the header (the
// status strip and the header stay). Opened by a click on the preset name in the header, by
// "Browse sounds" on a channel page, or from the menus; Escape, CLOSE or another click on the
// name closes it.
//
// KITS lists the banks (FACTORY, TECHNO/ELECTRO, USER) as plain sections with their groups as
// headings, each kit with its six channel names. SOUNDS lists the sound library (presets::sounds()
// plus the channels of the USER bank's kits), filtered by role, and loads a sound into the target
// channel. A click or the up/down keys play a preview without loading anything (PREVIEW turns it
// off); a double-click, Enter or LOAD loads. Syd Drums Single has only SOUNDS.
#pragma once

#include "Controls.h"
#include "Presets.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ui
{
class Browser final : public juce::Component, public juce::TooltipClient
{
public:
    enum Tab
    {
        kKits,
        kSounds
    };

    // What the browser asks of the editor: loading goes through it, so the preset reference and
    // the undo steps are handled in one place.
    struct Host
    {
        std::function<void(int bank, int index)> loadKit; // bank: 0.. built-in, PluginProcessor::kUserBank
        std::function<void(const Sound&, int ch, int builtInIndex)> loadSound; // builtInIndex: in presets::sounds(), or -1
        std::function<void()> close;
        std::function<void(bool on)> previewChanged; // the PREVIEW switch, remembered per user
    };

    Browser(Context& ctx, Host host);
    ~Browser() override;

    void setPreviewOn(bool on) { previewOn_ = on; repaint(); }

    // Rebuilds the lists (the USER bank may have changed) and puts the cursor on the loaded kit,
    // or on the sound the target channel holds. ch: the target channel for SOUNDS.
    void open(Tab tab, int ch);
    Tab tab() const { return tab_; }
    int target() const { return target_; }

    void refresh(); // from the editor's timer while the browser shows

    void paint(juce::Graphics&) override;
    void resized() override;
    void lookAndFeelChanged() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
    juce::String getTooltip() override;

    // for the snapshot tool: put the cursor on the n-th entry of the list (no preview)
    void selectEntry(int n);

private:
    class List;
    struct Row
    {
        enum Kind
        {
            kBank,
            kGroup,
            kNote,
            kItem
        } kind = kItem;
        juce::String text, note;
        int bank = -1, index = -1; // KITS
        int sound = -1;            // SOUNDS: index in sounds_
        int y = 0, h = 0;

        Row(Kind k, juce::String t, juce::String n = {}) : kind(k), text(std::move(t)), note(std::move(n)) {}
    };
    struct Jump // an entry of the left column: a bank or group heading (KITS) or a role (SOUNDS)
    {
        juce::String text, note;
        bool major = false;
        int row = -1;        // KITS: the heading row it jumps to
        juce::String role;   // SOUNDS: the role it filters ("" = ALL)
        juce::Rectangle<float> area {};

        Jump(juce::String t, juce::String n, bool m = false, int r = -1) : text(std::move(t)), note(std::move(n)), major(m), row(r) {}
    };

    void buildSounds();
    void buildRows();
    void buildJumps();
    void setTab(Tab t);
    void setFilter(const juce::String& role);
    void moveCursor(int row, bool preview, bool scroll = true);
    void step(int delta, bool preview);
    void preview(int row);
    void load(int row);
    int itemRow(int from, int delta) const; // the next item row from `from` in direction delta
    int rowAt(int y) const;
    int currentKitRow() const;
    int currentSoundRow() const;
    const Kit* kitOf(const Row& r) const;
    std::vector<juce::String> roles() const; // the sound roles, plus OTHER for unnamed USER channels
    static std::string soundKey(const syd::ChannelParams& p, int curve);

    juce::Rectangle<float> tabArea(int i) const;
    juce::Rectangle<float> previewArea() const, loadArea() const, closeArea() const, targetArea(int ch) const;
    juce::String headline() const; // the cursor's name, set large above the list
    juce::String subline() const;

    Context& ctx_;
    Host host_;
    std::unique_ptr<List> list_;
    std::unique_ptr<juce::Viewport> viewport_;

    Tab tab_ = kKits;
    int target_ = 0;
    juce::String filter_; // SOUNDS role filter, "" = ALL
    std::vector<Sound> sounds_; // built-in, then the USER bank's channels
    std::vector<std::string> soundKeys_;
    std::vector<Kit> userKits_; // by slot (Syd Drums)
    int builtInSounds_ = 0;
    std::vector<Row> rows_;
    std::vector<Jump> jumps_;
    int cursor_ = -1, hoverRow_ = -1;
    juce::Point<float> mouse_;
    bool previewOn_ = true;

    // what refresh() watches
    PluginProcessor::PresetRef shownRef_;
    std::string shownTargetKey_;
    int currentRow_ = -1; // the loaded kit, or the sound the target channel holds
};
} // namespace ui
