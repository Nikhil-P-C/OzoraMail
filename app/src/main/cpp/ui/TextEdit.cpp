#include "ui/TextEdit.h"

namespace om {

void TextEdit::setText(const std::string& s, bool atEnd) {
    m_text = s; m_caret = m_anchor = atEnd ? s.size() : 0; m_layoutW = -1; m_composing.clear();
    if (onChange) onChange();
}
void TextEdit::pushUndo(bool force) {
    const uint32_t now = SDL_GetTicks();
    if (!force && !m_undo.empty() && now - m_lastEditTick < 900) { m_lastEditTick = now; return; }   // coalesce fast typing
    m_undo.push_back({m_text, m_caret, m_anchor}); if (m_undo.size() > 100) m_undo.erase(m_undo.begin());
    m_redo.clear(); m_lastEditTick = now;
}
void TextEdit::edit(const std::string& t, size_t c) {
    m_text = t; m_caret = m_anchor = std::min(c, t.size()); m_layoutW = -1; m_preferredX = -1; m_blinkT = (float)SDL_GetTicks();
    if (onChange) onChange();
}
void TextEdit::deleteSelection() {
    size_t a = std::min(m_caret, m_anchor), b = std::max(m_caret, m_anchor);
    if (a == b) return;
    std::string t = m_text; t.erase(a, b - a); edit(t, a);
}
void TextEdit::insert(const std::string& s) {
    if (s.empty()) return;
    pushUndo(!(m_caret != m_anchor));
    size_t a = std::min(m_caret, m_anchor), b = std::max(m_caret, m_anchor);
    std::string ins = s;
    if (!multiline) { for (auto& c : ins) if (c == '\n' || c == '\r') c = ' '; }
    if (m_text.size() - (b - a) + ins.size() > maxLen) return;
    std::string t = m_text; t.replace(a, b - a, ins); edit(t, a + ins.size());
}

size_t TextEdit::wordLeft(size_t i) const {
    while (i > 0 && m_text[i - 1] == ' ') --i;
    while (i > 0 && m_text[i - 1] != ' ' && m_text[i - 1] != '\n') i = utf8Prev(m_text, i);
    return i;
}
size_t TextEdit::wordRight(size_t i) const {
    while (i < m_text.size() && m_text[i] != ' ' && m_text[i] != '\n') i = utf8Next(m_text, i);
    while (i < m_text.size() && m_text[i] == ' ') ++i;
    return i;
}

bool TextEdit::handleKey(const SDL_Event& e) {
    const SDL_Keycode k = e.key.key; const SDL_Keymod mod = e.key.mod;
    const bool ctrl = (mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0, shift = (mod & SDL_KMOD_SHIFT) != 0;
    switch (k) {
        case SDLK_BACKSPACE:
            if (m_caret != m_anchor) { pushUndo(true); deleteSelection(); }
            else if (m_caret > 0) { pushUndo(); size_t to = ctrl ? wordLeft(m_caret) : utf8Prev(m_text, m_caret); std::string t = m_text; t.erase(to, m_caret - to); edit(t, to); }
            else if (onBackspaceEmpty) onBackspaceEmpty();
            return true;
        case SDLK_DELETE:
            if (m_caret != m_anchor) { pushUndo(true); deleteSelection(); }
            else if (m_caret < m_text.size()) { pushUndo(); size_t to = ctrl ? wordRight(m_caret) : utf8Next(m_text, m_caret); std::string t = m_text; t.erase(m_caret, to - m_caret); edit(t, m_caret); }
            return true;
        case SDLK_LEFT:
            if (!shift && m_caret != m_anchor) moveCaret(std::min(m_caret, m_anchor), false);
            else moveCaret(ctrl ? wordLeft(m_caret) : utf8Prev(m_text, m_caret), shift);
            m_preferredX = -1; return true;
        case SDLK_RIGHT:
            if (!shift && m_caret != m_anchor) moveCaret(std::max(m_caret, m_anchor), false);
            else moveCaret(ctrl ? wordRight(m_caret) : utf8Next(m_text, m_caret), shift);
            m_preferredX = -1; return true;
        case SDLK_UP: case SDLK_DOWN: {
            if (!multiline || !m_p || m_lines.empty()) return k == SDLK_UP || k == SDLK_DOWN ? false : true;
            size_t li = lineOf(m_caret);
            if (m_preferredX < 0) m_preferredX = xOf(*m_p, m_caret);
            if (k == SDLK_UP && li == 0) { moveCaret(0, shift); return true; }
            if (k == SDLK_DOWN && li + 1 >= m_lines.size()) { moveCaret(m_text.size(), shift); return true; }
            const Line& L = m_lines[k == SDLK_UP ? li - 1 : li + 1];
            std::string seg = m_text.substr(L.start, L.end - L.start);
            if (!seg.empty() && seg.back() == '\n') seg.pop_back();
            float px = m_preferredX; size_t idx = L.start + m_p->caretIndexAt(seg, font, px);
            moveCaret(idx, shift); return true;
        }
        case SDLK_HOME: moveCaret(ctrl || !multiline || m_lines.empty() ? 0 : m_lines[lineOf(m_caret)].start, shift); return true;
        case SDLK_END: {
            size_t to = m_text.size();
            if (!ctrl && multiline && !m_lines.empty()) { to = m_lines[lineOf(m_caret)].end; if (to > 0 && to <= m_text.size() && m_text[to - 1] == '\n') --to; }
            moveCaret(to, shift); return true;
        }
        case SDLK_RETURN: case SDLK_KP_ENTER:
            if (multiline) { pushUndo(true); insert("\n"); } else if (onSubmit) onSubmit();
            return true;
        case SDLK_TAB: if (onTab) { onTab(); return true; } return false;
        case SDLK_A: if (ctrl) { selectAll(); return true; } break;
        case SDLK_C: if (ctrl) { if (m_caret != m_anchor) SDL_SetClipboardText(m_text.substr(std::min(m_caret, m_anchor), std::max(m_caret, m_anchor) - std::min(m_caret, m_anchor)).c_str()); return true; } break;
        case SDLK_X: if (ctrl) {
            if (m_caret != m_anchor) { size_t a = std::min(m_caret, m_anchor), b = std::max(m_caret, m_anchor); SDL_SetClipboardText(m_text.substr(a, b - a).c_str()); pushUndo(true); deleteSelection(); }
            return true; } break;
        case SDLK_V: if (ctrl) { char* c = SDL_GetClipboardText(); if (c) { std::string s = c; SDL_free(c); insert(s); } return true; } break;
        case SDLK_Z: if (ctrl) {
            if (shift) { if (!m_redo.empty()) { m_undo.push_back({m_text, m_caret, m_anchor}); Snap s = m_redo.back(); m_redo.pop_back(); edit(s.text, s.caret); } }
            else if (!m_undo.empty()) { m_redo.push_back({m_text, m_caret, m_anchor}); Snap s = m_undo.back(); m_undo.pop_back(); edit(s.text, s.caret); }
            return true; } break;
        case SDLK_Y: if (ctrl) { if (!m_redo.empty()) { m_undo.push_back({m_text, m_caret, m_anchor}); Snap s = m_redo.back(); m_redo.pop_back(); edit(s.text, s.caret); } return true; } break;
        default: break;
    }
    return false;
}

bool TextEdit::handleEvent(const SDL_Event& e) {
    if (!m_focused) return false;
    if (e.type == SDL_EVENT_TEXT_INPUT) { m_composing.clear(); insert(e.text.text); return true; }
    if (e.type == SDL_EVENT_TEXT_EDITING) { m_composing = e.edit.text ? e.edit.text : ""; return true; }
    if (e.type == SDL_EVENT_KEY_DOWN) return handleKey(e);
    return false;
}

// ---- layout --------------------------------------------------------------------------------------------------------
void TextEdit::layout(Painter& p, float width) {
    if (m_layoutW == width && m_layoutText == m_text) return;
    m_layoutW = width; m_layoutText = m_text; m_lines.clear();
    if (!multiline) { m_lines.push_back({0, m_text.size()}); return; }
    size_t ps = 0;
    while (true) {
        size_t pe = m_text.find('\n', ps); bool last = pe == std::string::npos; if (last) pe = m_text.size();
        size_t pos = ps;
        if (pe == ps) m_lines.push_back({ps, last ? pe : pe + 1});
        while (pos < pe) {
            size_t fit = p.fitBytes(m_text.c_str() + pos, pe - pos, font, width);
            if (pos + fit >= pe) { m_lines.push_back({pos, last ? pe : pe + 1}); break; }
            size_t brk = pos + std::max<size_t>(fit, 1);
            size_t sp = m_text.rfind(' ', pos + fit);
            if (sp != std::string::npos && sp > pos) brk = sp + 1;
            m_lines.push_back({pos, brk}); pos = brk;
        }
        if (last) break;
        ps = pe + 1;
    }
    if (m_lines.empty()) m_lines.push_back({0, 0});
}
size_t TextEdit::lineOf(size_t idx) const {
    for (size_t i = 0; i < m_lines.size(); ++i) {
        bool lastLine = i + 1 == m_lines.size();
        if (idx < m_lines[i].end || lastLine) return i;
        if (idx == m_lines[i].end) {                       // boundary: belongs to the next line unless this line wrapped on a space/newline end
            continue;
        }
    }
    return m_lines.empty() ? 0 : m_lines.size() - 1;
}
float TextEdit::xOf(Painter& p, size_t idx) const {
    if (m_lines.empty()) return 0;
    const Line& L = m_lines[lineOf(idx)];
    size_t a = L.start, b = std::min(idx, L.end);
    return p.textWidth(m_text.substr(a, b - a), font);
}
float TextEdit::contentHeight(Painter& p, float width) {
    layout(p, width);
    return std::max<size_t>(1, m_lines.size()) * p.lineHeight(font);
}
size_t TextEdit::indexAt(Painter& p, float x, float y) const {
    if (m_lines.empty()) return 0;
    const float lh = p.lineHeight(font);
    int li = multiline ? (int)std::floor(y / lh) : 0;
    li = std::clamp(li, 0, (int)m_lines.size() - 1);
    const Line& L = m_lines[li];
    std::string seg = m_text.substr(L.start, L.end - L.start);
    bool endsNl = !seg.empty() && seg.back() == '\n'; if (endsNl) seg.pop_back();
    size_t idx = L.start + p.caretIndexAt(seg, font, x);
    return std::min(idx, endsNl ? L.end - 1 : L.end);
}

void TextEdit::draw(Painter& p, Gui& g, UiId id, Rect box, const Theme& th, Color textColor, bool requestFocus) {
    m_p = &p; m_lastW = box.w;
    layout(p, box.w);
    const float lh = p.lineHeight(font);
    m_boxAbs = p.toAbs(box);
    if (requestFocus && !m_focused) g.setFocus(this);

    if (!multiline) {                                      // keep the caret inside the visible window
        float cx = xOf(p, m_caret) + (m_composing.empty() ? 0 : p.textWidth(m_composing, font));
        if (cx - m_scrollX > box.w - 4) m_scrollX = cx - box.w + 4;
        if (cx - m_scrollX < 0) m_scrollX = cx;
        float total = p.textWidth(m_text, font);
        if (total <= box.w) m_scrollX = 0;
    } else m_scrollX = 0;

    // pointer: place caret / drag-select (absolute dp coords come from Gui)
    TextEdit* self = this; Painter* pp = &p;
    g.dragRegion(id, box, [self, pp, id, &g](DragPhase ph, float ax, float ay) {
        float lx = ax - self->m_boxAbs.x + self->m_scrollX, ly = ay - self->m_boxAbs.y;
        size_t idx = self->indexAt(*pp, lx, ly);
        if (ph == DragPhase::Begin) {
            g.setFocus(self);
            if (g.lastClicks() >= 2) {                     // double click: select the word
                size_t a = idx, b = idx;
                while (a > 0 && self->m_text[a - 1] != ' ' && self->m_text[a - 1] != '\n') a = utf8Prev(self->m_text, a);
                while (b < self->m_text.size() && self->m_text[b] != ' ' && self->m_text[b] != '\n') b = utf8Next(self->m_text, b);
                self->m_anchor = a; self->m_caret = b;
            } else { self->m_caret = self->m_anchor = idx; }
            self->m_blinkT = (float)SDL_GetTicks();
        } else if (ph == DragPhase::Move) { self->m_caret = idx; }
        (void)id;
    });

    p.pushClip(Rect{box.x - 2, box.y - 2, box.w + 4, box.h + 4});
    if (m_text.empty() && m_composing.empty() && !hint.empty()) p.text(box.x, box.y, hint, font, th.onSurfaceVar, box.w);
    const size_t sa = std::min(m_caret, m_anchor), sb = std::max(m_caret, m_anchor);
    for (size_t i = 0; i < m_lines.size(); ++i) {
        const Line& L = m_lines[i];
        const float y = box.y + (multiline ? i * lh : 0);
        if (multiline && (y + lh < p.currentClip().y - p.originY() || y > p.currentClip().y + p.currentClip().h - p.originY())) continue;   // culled
        std::string seg = m_text.substr(L.start, L.end - L.start);
        if (!seg.empty() && seg.back() == '\n') seg.pop_back();
        std::string shown = seg; while (!shown.empty() && shown.back() == ' ' && L.end != m_text.size()) shown.pop_back();
        const float ox = box.x - m_scrollX;
        if (sa != sb && sb > L.start && sa < L.end) {
            size_t a = std::max(sa, L.start), b = std::min(sb, L.end);
            float x0 = p.textWidth(m_text.substr(L.start, a - L.start), font), x1 = p.textWidth(m_text.substr(L.start, b - L.start), font);
            if (b == L.end && b > 0 && m_text[b - 1] == '\n') x1 += 5;
            p.fillRect(Rect{ox + x0, y, std::max(2.0f, x1 - x0), lh}, withAlpha(th.primary, 0.28f));
        }
        if (!shown.empty()) p.text(ox, y, shown, font, textColor);
    }
    // caret + composition
    const size_t li = lineOf(m_caret);
    const float cy = box.y + (multiline ? li * lh : 0);
    float cx = box.x - m_scrollX + xOf(p, m_caret);
    if (!m_composing.empty()) {
        float w = p.textWidth(m_composing, font);
        p.text(cx, cy, m_composing, font, textColor);
        p.fillRect(Rect{cx, cy + lh - 2, w, 1.2f}, textColor);
        cx += w;
    }
    m_caretRect = Rect{cx - box.x, cy - box.y, 2, lh};
    if (m_focused && m_caret == m_anchor && (((SDL_GetTicks() - (uint32_t)m_blinkT) / 530) % 2) == 0)
        p.fillRect(Rect{cx, cy + 1, 2, lh - 2}, th.primary);
    p.popClip();

    if (m_focused) {                                       // tell the IME / soft keyboard where we are typing
        if (SDL_Window* w = SDL_GetRenderWindow(p.renderer())) {
            const float d = SDL_GetWindowPixelDensity(w) > 0 ? SDL_GetWindowPixelDensity(w) : 1.0f;
            SDL_Rect r{(int)(m_boxAbs.x * p.scale() / d), (int)(m_boxAbs.y * p.scale() / d), (int)(m_boxAbs.w * p.scale() / d), (int)(lh * p.scale() / d)};
            SDL_SetTextInputArea(w, &r, (int)((cx - box.x) * p.scale() / d));
        }
    }
}

} // namespace om
