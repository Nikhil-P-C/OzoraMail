// ui/TextEdit.h - editable text for fields and the compose body: caret, selection, IME composition, clipboard, undo.
// Single-line (scrolls horizontally, Enter = submit) or multi-line (wraps, grows to its content height).
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "ui/Gui.h"
#include "ui/Theme.h"

namespace om {

class TextEdit {
public:
    bool multiline = false;
    std::string hint;
    Font font = font::bodyL;
    size_t maxLen = 20000;
    std::function<void()> onChange, onSubmit, onTab;
    std::function<void()> onBackspaceEmpty;           // lets a chip field delete its last chip

    // ---- content ----
    const std::string& text() const { return m_text; }
    void setText(const std::string& s, bool caretAtEnd = true);
    void insert(const std::string& s);                // replaces the selection
    void clear() { setText(""); }
    bool empty() const { return m_text.empty(); }
    void selectAll() { m_anchor = 0; m_caret = m_text.size(); }
    size_t caret() const { return m_caret; }
    void setCaret(size_t i) { m_caret = m_anchor = std::min(i, m_text.size()); }

    // ---- focus ----
    void setFocused(bool f) { m_focused = f; m_blinkT = (float)SDL_GetTicks(); if (!f) { m_composing.clear(); } }
    bool focused() const { return m_focused; }

    // ---- input / drawing ----
    bool handleEvent(const SDL_Event& e);
    float contentHeight(Painter& p, float width);                       // multi-line: height needed at `width`
    void draw(Painter& p, Gui& g, UiId id, Rect box, const Theme& th, Color textColor, bool requestFocus = false);
    Rect caretRect() const { return m_caretRect; }                      // local to the box origin, from the last draw()
    float lastWidth() const { return m_lastW; }

private:
    struct Line { size_t start, end; };
    void layout(Painter& p, float width);
    size_t lineOf(size_t idx) const;
    float xOf(Painter& p, size_t idx) const;                            // x within its line
    size_t indexAt(Painter& p, float x, float y) const;
    void pushUndo(bool force = false);
    void edit(const std::string& newText, size_t newCaret);
    void deleteSelection();
    void moveCaret(size_t to, bool extend) { m_caret = to; if (!extend) m_anchor = to; m_blinkT = (float)SDL_GetTicks(); }
    size_t wordLeft(size_t i) const; size_t wordRight(size_t i) const;
    bool handleKey(const SDL_Event& e);

    std::string m_text, m_composing;
    size_t m_caret = 0, m_anchor = 0;
    bool m_focused = false;
    std::vector<Line> m_lines;
    float m_layoutW = -1, m_lastW = 0, m_scrollX = 0, m_blinkT = 0, m_preferredX = -1;
    std::string m_layoutText;
    struct Snap { std::string text; size_t caret, anchor; };
    std::vector<Snap> m_undo, m_redo;
    uint32_t m_lastEditTick = 0;
    Rect m_caretRect{0, 0, 0, 0}, m_boxAbs{0, 0, 0, 0};
    Painter* m_p = nullptr;
};

} // namespace om
