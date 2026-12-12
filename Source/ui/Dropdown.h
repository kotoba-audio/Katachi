#pragma once

#include "Theme.h"

namespace katachi::ui
{
/** One entry of a dropdown menu. */
struct MenuItem
{
    MenuItem() = default;
    MenuItem (int itemId, juce::String itemText) : id (itemId), text (std::move (itemText)) {}

    int id = 0;
    juce::String text;
    juce::String detail;                                           // right-aligned, monospace
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon; // optional
    bool enabled = true;
    bool ticked = false;
    bool separatorBefore = false;
    bool monospaced = false;                                        // the text is a value (JetBrains Mono)
};

/** The list itself. Drawn inside the editor (not a separate window), so it scales with it and
    clicks elsewhere in the editor still reach their target. */
class DropdownMenu final : public juce::Component
{
public:
    DropdownMenu (std::vector<MenuItem> items, std::function<void (int)> onSelect);

    int getIdealHeight() const;
    int getIdealWidth() const;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    int itemAt (float y) const;
    juce::Rectangle<float> itemBounds (int index) const;
    void choose (int index);

    std::vector<MenuItem> items;
    std::function<void (int)> onSelect;
    int highlighted = -1;
    bool hasIcons = false;

    static constexpr int kItemHeight = 28, kSeparatorHeight = 9, kPadding = 1, kTickWidth = 22;
};

/** Owns the (single) open menu of an editor and closes it on any click outside of it. */
class MenuHost final : private juce::MouseListener
{
public:
    explicit MenuHost (juce::Component& root);
    ~MenuHost() override;

    enum class Direction { Up, Down };

    /** Opens a menu anchored on 'owner' (above it for Direction::Up). Replaces any open menu. */
    void show (juce::Component& owner, std::vector<MenuItem> items, std::function<void (int)> onSelect,
               Direction direction, int minWidth = 0, bool alignRightEdges = false);

    void close();
    bool isOpen() const noexcept { return menu != nullptr; }
    bool isOpenFor (const juce::Component& owner) const noexcept { return menu != nullptr && currentOwner == &owner; }

private:
    void mouseDown (const juce::MouseEvent&) override;

    juce::Component& root;
    std::unique_ptr<DropdownMenu> menu;
    juce::Component::SafePointer<juce::Component> currentOwner;
};

/** "Label ▾" trigger: optional leading icon, caret. Clicking toggles its menu through a MenuHost. */
class DropdownButton final : public juce::Component
{
public:
    DropdownButton() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void setText (const juce::String& newText);
    void setIcon (std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> newIcon);
    /** The text is a value (slope...): JetBrains Mono instead of Unageo. */
    void setMonospaced (bool shouldBeMonospaced) { monospaced = shouldBeMonospaced; repaint(); }

    /** Called on click: build and show the menu here (or close it if it is open). */
    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::String text;
    std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> icon;
    bool monospaced = false;
};
} // namespace katachi::ui
