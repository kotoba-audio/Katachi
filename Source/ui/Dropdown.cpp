#include "Dropdown.h"

namespace katachi::ui
{
DropdownMenu::DropdownMenu (std::vector<MenuItem> list, std::function<void (int)> callback)
    : items (std::move (list)), onSelect (std::move (callback))
{
    for (const auto& item : items)
        hasIcons = hasIcons || item.icon != nullptr;

    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int DropdownMenu::getIdealHeight() const
{
    int h = 2 * kPadding;

    for (const auto& item : items)
        h += kItemHeight + (item.separatorBefore ? kSeparatorHeight : 0);

    return h;
}

int DropdownMenu::getIdealWidth() const
{
    const auto textFont = uiFont (12.0f, Weight::Medium);
    const auto detailFont = monoFont (11.0f);
    float w = 0.0f;

    for (const auto& item : items)
    {
        float row = juce::GlyphArrangement::getStringWidth (textFont, item.text);

        if (item.detail.isNotEmpty())
            row += 24.0f + juce::GlyphArrangement::getStringWidth (detailFont, item.detail);

        w = std::max (w, row);
    }

    return (int) std::ceil (w) + 2 * 12 + (hasIcons ? 26 : 0) + 18;
}

juce::Rectangle<float> DropdownMenu::itemBounds (int index) const
{
    float y = (float) kPadding;

    for (int i = 0; i < (int) items.size(); ++i)
    {
        if (items[(size_t) i].separatorBefore)
            y += (float) kSeparatorHeight;

        if (i == index)
            return { (float) kPadding, y, (float) (getWidth() - 2 * kPadding), (float) kItemHeight };

        y += (float) kItemHeight;
    }

    return {};
}

int DropdownMenu::itemAt (float y) const
{
    for (int i = 0; i < (int) items.size(); ++i)
    {
        const auto b = itemBounds (i);

        if (y >= b.getY() && y < b.getBottom())
            return items[(size_t) i].enabled ? i : -1;
    }

    return -1;
}

void DropdownMenu::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (palette::panelRaised);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (palette::borderPanel);
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);

    for (int i = 0; i < (int) items.size(); ++i)
    {
        const auto& item = items[(size_t) i];
        auto row = itemBounds (i);

        if (item.separatorBefore)
        {
            g.setColour (palette::border);
            g.fillRect (row.getX() + 6.0f, row.getY() - (float) kSeparatorHeight * 0.5f - 0.5f, row.getWidth() - 12.0f, 1.0f);
        }

        const bool hot = i == highlighted && item.enabled;

        if (hot)
        {
            g.setColour (palette::text.withAlpha (0.08f));
            g.fillRoundedRectangle (row, 5.0f);
        }

        const auto ink = ! item.enabled ? palette::textSecondary.withAlpha (0.45f)
                                        : (hot || item.ticked ? palette::text : palette::textSecondary);
        auto content = row.reduced (8.0f, 0.0f);

        if (hasIcons)
        {
            auto iconBox = content.removeFromLeft (20.0f).withSizeKeepingCentre (18.0f, 12.0f);

            if (item.icon)
                item.icon (g, iconBox, ink);

            content.removeFromLeft (6.0f);
        }

        if (item.ticked)
        {
            g.setColour (palette::text);
            g.fillEllipse (content.getRight() - 6.0f, content.getCentreY() - 2.5f, 5.0f, 5.0f);
            content.removeFromRight (14.0f);
        }

        if (item.detail.isNotEmpty())
        {
            g.setFont (monoFont (11.0f));
            g.setColour (ink.withMultipliedAlpha (0.8f));
            g.drawText (item.detail, content, juce::Justification::centredRight, false);
        }

        g.setFont (uiFont (12.0f, Weight::Medium));
        g.setColour (ink);
        g.drawText (item.text, content, juce::Justification::centredLeft, true);
    }
}

void DropdownMenu::mouseMove (const juce::MouseEvent& e)
{
    const int i = itemAt (e.position.y);

    if (i != highlighted)
    {
        highlighted = i;
        repaint();
    }
}

void DropdownMenu::mouseExit (const juce::MouseEvent&)
{
    highlighted = -1;
    repaint();
}

void DropdownMenu::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown() && ! getLocalBounds().contains (e.getPosition()))
        return;

    choose (itemAt (e.position.y));
}

bool DropdownMenu::keyPressed (const juce::KeyPress& key)
{
    const int n = (int) items.size();

    auto step = [&] (int dir)
    {
        for (int k = 1; k <= n; ++k)
        {
            const int i = ((highlighted < 0 ? (dir > 0 ? -1 : 0) : highlighted) + dir * k + n * 2) % n;

            if (items[(size_t) i].enabled)
            {
                highlighted = i;
                repaint();
                return;
            }
        }
    };

    if (key == juce::KeyPress::downKey) { step (1);  return true; }
    if (key == juce::KeyPress::upKey)   { step (-1); return true; }
    if (key == juce::KeyPress::returnKey) { choose (highlighted); return true; }
    if (key == juce::KeyPress::escapeKey) { choose (-1); return true; }
    return false;
}

void DropdownMenu::choose (int index)
{
    // The callback may delete this menu: copy what we need first.
    auto callback = onSelect;
    const int id = juce::isPositiveAndBelow (index, (int) items.size()) ? items[(size_t) index].id : 0;

    if (id != 0 || index < 0)
        if (callback)
            callback (id);
}

//==================================================================================================
MenuHost::MenuHost (juce::Component& r) : root (r)
{
    root.addMouseListener (this, true);
}

MenuHost::~MenuHost()
{
    root.removeMouseListener (this);
}

void MenuHost::show (juce::Component& owner, std::vector<MenuItem> items, std::function<void (int)> onSelect,
                     Direction direction, int minWidth, bool alignRightEdges)
{
    close();

    menu = std::make_unique<DropdownMenu> (std::move (items), [this, onSelect] (int id)
    {
        // DropdownMenu::choose() runs this from a copy and touches nothing afterwards, and JUCE
        // checks for deletion after mouse callbacks: closing synchronously is safe.
        close();

        if (id != 0 && onSelect)
            onSelect (id);
    });

    currentOwner = &owner;

    const auto anchor = root.getLocalArea (&owner, owner.getLocalBounds());
    const int width = std::max ({ minWidth, anchor.getWidth(), menu->getIdealWidth() });
    const int height = std::min (menu->getIdealHeight(), root.getHeight() - 16);
    const int preferredX = alignRightEdges ? anchor.getRight() - width : anchor.getX();
    const int x = juce::jlimit (8, std::max (8, root.getWidth() - width - 8), preferredX);
    int y = direction == Direction::Up ? anchor.getY() - 6 - height : anchor.getBottom() + 6;
    y = juce::jlimit (8, std::max (8, root.getHeight() - height - 8), y);

    menu->setBounds (x, y, width, height);
    root.addAndMakeVisible (*menu);
    menu->toFront (true);
}

void MenuHost::close()
{
    if (menu != nullptr)
    {
        root.removeChildComponent (menu.get());
        menu.reset();
    }

    currentOwner = nullptr;
}

void MenuHost::mouseDown (const juce::MouseEvent& e)
{
    if (menu == nullptr)
        return;

    auto* target = e.eventComponent;

    // Clicks inside the menu are its own; the owner toggles its menu itself.
    if (target == menu.get() || menu->isParentOf (target) || target == currentOwner.getComponent())
        return;

    close();
}

//==================================================================================================
void DropdownButton::setText (const juce::String& newText)
{
    if (newText != text)
    {
        text = newText;
        repaint();
    }
}

void DropdownButton::setIcon (std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> newIcon)
{
    icon = std::move (newIcon);
    repaint();
}

void DropdownButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const bool over = isMouseOver() && isEnabled();

    if (bordered)
    {
        g.setColour (palette::panel);
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (over ? palette::textSecondary : palette::border);
        g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
    }
    else if (over)
    {
        g.setColour (palette::text.withAlpha (0.06f));
        g.fillRoundedRectangle (bounds, 5.0f);
    }

    const auto ink = over ? palette::text : palette::text.withAlpha (0.9f);
    auto content = bounds.reduced (9.0f, 0.0f);
    drawCaret (g, content.removeFromRight (10.0f), palette::textSecondary);

    if (icon)
    {
        icon (g, content.removeFromLeft (18.0f).withSizeKeepingCentre (18.0f, 12.0f), ink);
        content.removeFromLeft (7.0f);
    }

    g.setFont (uiFont (12.0f, Weight::Medium));
    g.setColour (ink);
    g.drawText (text, content, juce::Justification::centredLeft, true);
}

void DropdownButton::mouseDown (const juce::MouseEvent&)
{
    if (isEnabled() && onClick)
        onClick();
}
} // namespace katachi::ui
