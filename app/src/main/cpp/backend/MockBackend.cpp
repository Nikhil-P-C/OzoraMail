#include "backend/MockBackend.h"
#include <algorithm>

namespace om {

MockBackend::MockBackend() {
    m_groups = {{"studio", "STUDIO", "studio@ozora.team", 5}, {"support", "SUPPORT", "support@ozora.team", 3}};
    seed();
}

// ---- helpers -----------------------------------------------------------------------------------------------------
Thread* MockBackend::find(const Id& id) { for (Thread& t : m_threads) if (t.s.id == id) return &t; return nullptr; }
const Thread* MockBackend::find(const Id& id) const { for (const Thread& t : m_threads) if (t.s.id == id) return &t; return nullptr; }

std::string MockBackend::addressOf(const Id& scope) const {
    for (const Group& g : m_groups) if (g.id == scope) return g.address;
    return m_acc.email;
}

void MockBackend::refresh(Thread& t) const {
    ThreadSummary& s = t.s;
    s.count = (int)t.messages.size(); s.unread = false; s.hasAttachment = false; s.senders.clear();
    std::vector<std::string> seen;
    const std::string mine = lower(addressOf(s.scope));
    for (const Message& m : t.messages) {
        if (m.unread) s.unread = true;
        if (!m.attachments.empty()) s.hasAttachment = true;
        const std::string who = lower(m.from.email) == mine || lower(m.from.email) == lower(m_acc.email) ? "me" : m.from.display().substr(0, m.from.display().find(' '));
        if (std::find(seen.begin(), seen.end(), who) == seen.end()) { seen.push_back(who); s.senders += (s.senders.empty() ? "" : ", ") + who; }
    }
    if (t.messages.empty()) return;
    const Message& last = t.messages.back();
    s.lastFrom = last.from; s.date = last.date;
    std::string sn;                                            // first words of the body, newlines collapsed
    for (char c : last.body) { if (c == '\n' || c == '\r') c = ' '; if (c == ' ' && !sn.empty() && sn.back() == ' ') continue; sn += c; if (sn.size() > 140) break; }
    s.snippet = trim(sn);
}

Thread& MockBackend::add(const Id& scope, Folder f, const std::string& subject) {
    m_threads.push_back(Thread{});
    Thread& t = m_threads.back();
    t.s.id = "T" + std::to_string(m_next++); t.s.scope = scope; t.s.folder = f; t.s.subject = subject;
    return t;
}

Message& MockBackend::msg(Thread& t, const Person& from, std::vector<Person> to, int minutesAgo, const std::string& body, bool unread) {
    Message m; m.id = "M" + std::to_string(m_next++); m.from = from; m.to = std::move(to);
    m.date = time::now() - (time::Epoch)minutesAgo * 60; m.body = body; m.unread = unread;
    m.subject = t.messages.empty() ? t.s.subject : "Re: " + t.s.subject;
    t.messages.push_back(m);
    refresh(t);
    return t.messages.back();
}

// ---- reading -----------------------------------------------------------------------------------------------------
std::vector<ThreadSummary> MockBackend::list(const Id& scope, Folder folder) const {
    std::vector<ThreadSummary> out;
    for (const Thread& t : m_threads) if (t.s.scope == scope && t.s.folder == folder) out.push_back(t.s);
    std::sort(out.begin(), out.end(), [](const ThreadSummary& a, const ThreadSummary& b) { return a.date > b.date; });
    return out;
}
bool MockBackend::getThread(const Id& id, Thread& out) const { if (const Thread* t = find(id)) { out = *t; return true; } return false; }
int MockBackend::unread(const Id& scope, Folder folder) const {
    int n = 0; for (const Thread& t : m_threads) if (t.s.scope == scope && t.s.folder == folder && t.s.unread) ++n; return n;
}
std::vector<Person> MockBackend::suggest(const std::string& prefix, int max) const {
    std::vector<Person> out; const std::string p = lower(prefix); if (p.empty()) return out;
    for (const Person& c : m_contacts) if (has(lower(c.name), p) || startsWith(lower(c.email), p)) { out.push_back(c); if ((int)out.size() >= max) break; }
    return out;
}

// ---- actions -----------------------------------------------------------------------------------------------------
void MockBackend::move(const Ids& ids, Folder to) {
    for (const Id& id : ids) if (Thread* t = find(id)) t->s.folder = to;
    ++m_rev;
}
void MockBackend::archive(const Ids& ids) { move(ids, Folder::Archive); }
void MockBackend::moveToInbox(const Ids& ids) { move(ids, Folder::Inbox); }
void MockBackend::markSpam(const Ids& ids) { move(ids, Folder::Spam); }
void MockBackend::deleteForever(const Ids& ids) {
    m_threads.erase(std::remove_if(m_threads.begin(), m_threads.end(), [&](const Thread& t) { return std::find(ids.begin(), ids.end(), t.s.id) != ids.end(); }), m_threads.end());
    ++m_rev;
}
void MockBackend::setRead(const Ids& ids, bool read) {
    for (const Id& id : ids) {
        Thread* t = find(id); if (!t || t->messages.empty()) continue;
        if (read) for (Message& m : t->messages) m.unread = false;
        else t->messages.back().unread = true;
        refresh(*t);
    }
    ++m_rev;
}
std::vector<Folder> MockBackend::foldersOf(const Ids& ids) const {
    std::vector<Folder> out; for (const Id& id : ids) { const Thread* t = find(id); out.push_back(t ? t->s.folder : Folder::Inbox); } return out;
}
void MockBackend::restoreFolders(const Ids& ids, const std::vector<Folder>& f) {
    for (size_t i = 0; i < ids.size() && i < f.size(); ++i) if (Thread* t = find(ids[i])) t->s.folder = f[i];
    ++m_rev;
}

// ---- composing ---------------------------------------------------------------------------------------------------
void MockBackend::deliver(const Id& scope, const Person& from, const std::vector<Person>& to, const std::string& subject, const std::string& body) {
    Thread& t = add(scope, Folder::Inbox, subject);
    msg(t, from, to, 0, body, true);
}

Id MockBackend::send(const Draft& d) {
    Person from = d.from;
    if (from.email.empty()) from = d.scope == PERSONAL ? Person{m_acc.name, m_acc.email} : Person{m_acc.name, addressOf(d.scope)};
    Id mid;
    if (!d.replyToThread.empty() && find(d.replyToThread)) {
        Thread* t = find(d.replyToThread);
        Message& m = msg(*t, from, d.to, 0, d.body, false);
        m.cc = d.cc; m.subject = d.subject; mid = m.id;
    } else {
        Thread& t = add(d.scope, Folder::Sent, d.subject);
        Message& m = msg(t, from, d.to, 0, d.body, false);
        m.cc = d.cc; mid = m.id;
    }
    // Mail sent to one of our own addresses arrives in that mailbox (makes the demo feel alive, and tests Compose end to end).
    std::vector<Person> all = d.to; all.insert(all.end(), d.cc.begin(), d.cc.end());
    for (const Person& p : all) {
        if (lower(p.email) == lower(m_acc.email) && d.scope != PERSONAL) deliver(PERSONAL, from, d.to, d.subject, d.body);
        for (const Group& g : m_groups) if (lower(p.email) == lower(g.address) && g.id != d.scope) deliver(g.id, from, d.to, d.subject, d.body);
    }
    ++m_rev;
    return mid;
}

// ---- demo data (all names, companies and addresses are fictional) ---------------------------------------------------
void MockBackend::seed() {
    const Person ME{m_acc.name, m_acc.email};
    const Person priya{"Priya Nair", "priya.nair@moonlit.studio"}, daniel{"Daniel Okafor", "daniel@okafor.io"}, mei{"Mei Tanaka", "mei.tanaka@kumo.jp"},
        mom{"Mum", "meera.vale@homemail.com"}, leo{"Leo Brandt", "leo@brandt-design.de"}, sofia{"Sofia Marquez", "sofia.m@northwind.co"},
        orbit{"Orbit Bank", "alerts@orbitbank.com"}, lumen{"Lumen Travel", "bookings@lumentravel.com"}, stream{"StreamBox", "offers@streambox.tv"},
        devhub{"DevHub", "noreply@devhub.io"}, ravi{"Ravi Shankar", "ravi@shankar.dev"}, hana{"Hana Ito", "hana.ito@kumo.jp"},
        tomas{"Tomas Rivera", "tomas@rivera.co"}, nina{"Nina Fischer", "nina@pixelgilde.de"}, omar{"Omar Haddad", "omar@haddad.games"},
        prize{"Prize Desk", "claim@lucky-prizes.xyz"}, pharma{"Rx Direct", "deals@rx-direct-24.top"}, crypto{"Coin Rocket", "vip@coinrocket.biz"};
    const Person STUDIO{"Studio", "studio@ozora.team"}, SUPPORT{"Support", "support@ozora.team"};
    m_contacts = {priya, daniel, mei, mom, leo, sofia, ravi, hana, tomas, nina, omar, STUDIO, SUPPORT};

    // ================================================================ PERSONAL / INBOX ================================
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Playtest feedback - level 7 is too hard");
        msg(t, ME, {priya}, 60 * 30, "Hi Priya,\n\nDid you get a chance to run the new build with the testers? I want to lock the difficulty curve before Friday.\n\nThanks,\nAria");
        msg(t, priya, {ME}, 60 * 5, "Hey Aria!\n\nYes - we ran 12 sessions yesterday. Summary:\n\n  * Levels 1-6: smooth, completion rate 94%\n  * Level 7: only 41% finish; most drop at the falling platforms\n  * Level 9: boss reads as unfair on the first phase\n\nThe full spreadsheet and heatmap are attached.\n\nPriya", true)
            .attachments = {{"playtest-results-dec.xlsx", 184320}, {"level7-heatmap.png", 912384}}; refresh(t); }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Lunch Saturday? New ramen place");
        msg(t, mom, {ME}, 60 * 3, "Hello beta,\n\nYour father and I are going to try the new ramen place near the station on Saturday. Will you join us? We could go around 1.\n\nLove,\nMum", true); }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Your flight to Kyoto - check-in opens soon");
        msg(t, lumen, {ME}, 60 * 20, "Hi Aria,\n\nYour trip is almost here! Online check-in opens 24 hours before departure.\n\nBooking reference: KX7-PQ29\nOutbound: Thu, Dec 17 - Mumbai (BOM) 02:15 -> Osaka (KIX) 15:40\nReturn: Thu, Dec 24 - Osaka (KIX) 17:05 -> Mumbai (BOM) 23:10\n\nHave a great trip!", true)
            .attachments = {{"e-ticket-KX7PQ29.pdf", 245760}}; }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Re: Q4 roadmap draft");
        msg(t, daniel, {ME, priya}, 60 * 52, "Team,\n\nHere is my first pass at the Q4 roadmap. Main themes:\n\n1. Ship the level editor beta\n2. Multiplayer prototype (two players, one level)\n3. Accessibility pass on all menus\n\nPlease add comments directly in the doc.\n\nDaniel");
        msg(t, priya, {daniel, ME}, 60 * 40, "Looks good. I'd move accessibility earlier - it blocks the store listing.");
        msg(t, ME, {daniel, priya}, 60 * 26, "Agree with Priya. I can take the menu audit if Daniel handles the audio captions.");
        msg(t, daniel, {ME, priya}, 60 * 8, "Deal. I've updated the doc and moved accessibility to October. Marking this thread as resolved unless anyone objects.", true); }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Portfolio review on Monday");
        msg(t, sofia, {ME}, 60 * 75, "Hi Aria,\n\nWould Monday at 3 PM work for the portfolio review? Please bring your three strongest case studies and be ready to talk through the trade-offs you made.\n\nSofia", true); }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Can you review my PR?");
        msg(t, ravi, {ME}, 60 * 24 * 2 + 40, "Hey,\n\nWhen you have a minute, could you look at my PR for the scroll-physics refactor? I'd love a second pair of eyes before I merge.\n\nhttps://devhub.io/ozora/mail/pull/218\n\nRavi"); }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Photos from the weekend");
        msg(t, hana, {ME}, 60 * 24 * 4, "Aria!\n\nThe photos from the hike came out great. The sunrise one is my wallpaper now.\n\nHana").attachments = {{"IMG_2210.jpg", 3145728}, {"IMG_2224.jpg", 2831155}}; }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "Security alert: new sign-in from Pixel 9");
        msg(t, orbit, {ME}, 60 * 6, "We noticed a new sign-in to your Orbit Bank account.\n\nDevice: Pixel 9\nLocation: Mumbai, India\n\nIf this was you, no action is needed. If not, secure your account immediately.\n\nOrbit Bank Security", true); }
    {   Thread& t = add(PERSONAL, Folder::Inbox, "50% off annual plans - ends tonight");
        msg(t, stream, {ME}, 60 * 2, "Only a few hours left to grab StreamBox annual at half price. Thousands of films, no ads, cancel any time.\n\nThe StreamBox Team", true); }

    // ================================================================ PERSONAL / ARCHIVE ==============================
    {   Thread& t = add(PERSONAL, Folder::Archive, "Invoice #2043 from Brandt Design");
        msg(t, leo, {ME}, 60 * 24 * 9, "Hi Aria,\n\nAttached is the invoice for the icon set and the key art. Payment terms are 14 days.\n\nBest,\nLeo").attachments = {{"Invoice-2043.pdf", 98304}}; }
    {   Thread& t = add(PERSONAL, Folder::Archive, "Thanks for the intro!");
        msg(t, ME, {tomas}, 60 * 24 * 14 + 30, "Hi Tomas, meet Mei Tanaka - she runs the audio team at Kumo. I think you two should talk.");
        msg(t, mei, {ME, tomas}, 60 * 24 * 14, "Thanks for the intro, Aria! Tomas, happy to chat any day next week."); }
    {   Thread& t = add(PERSONAL, Folder::Archive, "[ozora/mail] Pull request #209 merged");
        msg(t, devhub, {ME}, 60 * 24 * 18, "ravi-shankar merged pull request #209 into main.\n\n  swipe-gesture refactor (+312 -148)"); }
    {   Thread& t = add(PERSONAL, Folder::Archive, "Your statement is ready");
        msg(t, orbit, {ME}, 60 * 24 * 21, "Your November statement is ready to view. Statement balance: Rs 24,310.55.").attachments = {{"statement-nov-2026.pdf", 327680}}; }

    // ================================================================ PERSONAL / SPAM =================================
    {   Thread& t = add(PERSONAL, Folder::Spam, "Congratulations - you've won!!!");
        msg(t, prize, {ME}, 60 * 24 + 10, "Dear winner, you have been selected to receive a cash prize. Click the link and enter your bank details to claim.", true); }
    {   Thread& t = add(PERSONAL, Folder::Spam, "Cheap meds, no prescription needed");
        msg(t, pharma, {ME}, 60 * 24 * 3, "Best prices guaranteed. Order now and get free worldwide shipping."); }

    // ================================================================ GROUP: STUDIO ===================================
    {   Thread& t = add("studio", Folder::Inbox, "Press kit request from PixelGilde");
        msg(t, nina, {STUDIO}, 60 * 4, "Hello Ozora team,\n\nWe are preparing a feature on small studios using SDL3 and would love to include Dino. Could you send a press kit with logos, a trailer link and two or three screenshots?\n\nDeadline is next Wednesday.\n\nNina Fischer, PixelGilde", true); }
    {   Thread& t = add("studio", Folder::Inbox, "Booth at IndieFest - confirm by Friday");
        msg(t, omar, {STUDIO}, 60 * 22, "Hi,\n\nWe have one small booth left at IndieFest in March. Fee is 400 EUR. Please confirm by Friday if you want it.\n\nOmar");
        msg(t, priya, {omar, STUDIO}, 60 * 9, "Looping in the team - I think it is worth it if we have a playable Dino build by then. Votes?", true); }
    {   Thread& t = add("studio", Folder::Inbox, "Invoice reminder - font licence");
        msg(t, leo, {STUDIO}, 60 * 24 * 2, "Friendly reminder that the licence invoice for the pixel font bundle is due this week.").attachments = {{"font-licence-invoice.pdf", 77824}}; }
    {   Thread& t = add("studio", Folder::Inbox, "Collab idea: soundtrack");
        msg(t, mei, {STUDIO}, 60 * 24 * 3, "Our audio team has a slot in January. If Ozora's End needs a soundtrack, let's talk."); }
    {   Thread& t = add("studio", Folder::Archive, "Welcome to the Ozora Studio mailing group");
        msg(t, daniel, {STUDIO}, 60 * 24 * 40, "Welcome everyone. This address reaches all five of us. Reply from here to answer as the studio."); }
    {   Thread& t = add("studio", Folder::Archive, "Trailer feedback round 2");
        msg(t, tomas, {STUDIO}, 60 * 24 * 12, "Cut 2 is much tighter. The boss-reveal music hit lands great."); }
    {   Thread& t = add("studio", Folder::Spam, "Boost your Steam wishlists x10");
        msg(t, crypto, {STUDIO}, 60 * 24 * 2, "We guarantee thousands of wishlists in 48 hours. Only 199 USD."); }

    // ================================================================ GROUP: SUPPORT ==================================
    {   Thread& t = add("support", Folder::Inbox, "Dino crashes when I resume the app");
        msg(t, {"Kenji Mori", "kenji.mori@example.jp"}, {SUPPORT}, 60 * 7, "Hi,\n\nI love the game but it freezes on a black screen after I switch apps and come back. Android 14, Pixel 8.\n\nThanks!\nKenji", true); }
    {   Thread& t = add("support", Folder::Inbox, "Refund request");
        msg(t, {"Lucia Perez", "lucia.perez@example.es"}, {SUPPORT}, 60 * 30, "Hello, I bought the soundtrack bundle by mistake. Could I get a refund?");
        msg(t, daniel, {{"Lucia Perez", "lucia.perez@example.es"}}, 60 * 12, "Hi Lucia, no problem - refund issued. It can take 3-5 days to show up."); }
    {   Thread& t = add("support", Folder::Archive, "Level editor on Windows 11?");
        msg(t, {"Sam Ortiz", "sam.ortiz@example.com"}, {SUPPORT}, 60 * 24 * 6, "Does the Dino Level Editor run on Windows 11? Great work!");
        msg(t, ME, {{"Sam Ortiz", "sam.ortiz@example.com"}}, 60 * 24 * 6 - 90, "Yes - Windows 10 and 11 are both supported. Download link is on the site."); }
    {   Thread& t = add("support", Folder::Spam, "Make money from home!!!");
        msg(t, prize, {SUPPORT}, 60 * 24 * 5, "Earn 5000 a week. No experience needed."); }

    for (Thread& t : m_threads) refresh(t);
}

} // namespace om
