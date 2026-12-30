#include "VerticalSelector.h"
#include <algorithm>
#include <cctype>

VerticalSelector::VerticalSelector(IView& display, IInput& input, InactivityManager& inactivityManager)
    : display(display), input(input), inactivityManager(inactivityManager) {}


int VerticalSelector::select(
        const std::string& title, 
        const std::vector<std::string>& options, 
        bool subMenu, 
        bool searchBar, 
        const std::vector<std::string>& options2,
        const std::vector<std::string>& shortcuts, 
        bool visibleMention,
        bool handleInactivity) 
{
    if (globalState.getVaultIsLocked()) return -1;
    size_t currentIndex = 0;
    LineEditor query;
    constexpr size_t pageSize = 4;
    std::vector<size_t> matches;
    std::vector<std::string> values, labels, keys;
    bool redraw = true;
    const auto refilter = [&] {
        matches.clear();
        const auto& needle = query.text();
        if (!needle.empty()) {
            matches.reserve(options.size());
            for (size_t i = 0; i < options.size(); ++i) {
                const auto& value = options[i];
                const auto match = std::search(value.begin(), value.end(), needle.begin(), needle.end(),
                    [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); });
                if (match != value.end()) matches.push_back(i);
            }
        }
        currentIndex = 0;
        redraw = true;
    };
    // Menu rows always refer back to the original list, even with duplicate labels.
    const auto row = [&](size_t i) { return query.text().empty() ? i : matches[i]; };
    inactivityManager.reset();
    while (true) {
        if (handleInactivity) {
            inactivityManager.update();
            if (inactivityManager.getVaultIsLocked()) return -1;
        }
        const auto count = query.text().empty() ? options.size() : matches.size();
        if (redraw) {
            if (searchBar) display.searchPrompt(title, query, subMenu);
            else display.topBar(title, subMenu, false);
            if (query.text().empty() && (options2.empty() || options2.size() >= count) &&
                (shortcuts.empty() || shortcuts.size() >= count)) {
                display.verticalSelection(options, currentIndex, pageSize, options2, shortcuts, visibleMention);
            } else {
                // Materialize only the visible page. Reuse its strings across keystrokes.
                const size_t start = currentIndex / pageSize * pageSize;
                const size_t length = std::min(pageSize, count - start);
                values.resize(length);
                if (!options2.empty()) labels.resize(length);
                if (!shortcuts.empty()) keys.resize(length);
                for (size_t i = 0; i < length; ++i) {
                    const auto source = row(start + i);
                    values[i] = options[source];
                    if (!labels.empty()) {
                        if (source < options2.size()) labels[i] = options2[source];
                        else labels[i].clear();
                    }
                    if (!keys.empty()) {
                        if (source < shortcuts.size()) keys[i] = shortcuts[source];
                        else keys[i].clear();
                    }
                }
                display.verticalSelection(values, currentIndex - start, pageSize, labels, keys, visibleMention);
            }
            redraw = false;
        }
        const char key = searchBar ? input.editKey() : input.handler();
        if (key == KEY_NONE) continue;
        if (handleInactivity && inactivityManager.consumeWake(input)) continue;
        if (key == KEY_CARET_LEFT || key == KEY_CARET_RIGHT) {
            if (searchBar && query.edit(key, 128, true)) {
                if (handleInactivity) inactivityManager.reset();
                display.searchPrompt(title, query, subMenu);
            }
            continue;
        }
        if (handleInactivity) inactivityManager.reset();

        if (!shortcuts.empty()) {
            for (size_t i = 0; i < count; ++i) {
                const auto source = row(i);
                if (source >= shortcuts.size()) break;
                const auto& shortcut = shortcuts[source];
                if (!shortcut.empty() && std::tolower(static_cast<unsigned char>(key)) ==
                    std::tolower(static_cast<unsigned char>(shortcut.front()))) return source;
            }
        }
        switch (key) {
            case KEY_ARROW_UP:
            case KEY_ARROW_DOWN:
                if (count != 0) {
                    const size_t step = key == KEY_ARROW_UP ? count - 1 : 1;
                    currentIndex = (currentIndex + step) % count;
                    redraw = true;
                }
                break;
            case KEY_OK:
                if (count != 0) return row(currentIndex);
                break;
            case KEY_BACKTICK:
            case KEY_ESC_CUSTOM:
            case KEY_ARROW_LEFT:
                return -1;
            default:
                if (searchBar && query.edit(key, 128, true)) refilter();
        }
    }
}
