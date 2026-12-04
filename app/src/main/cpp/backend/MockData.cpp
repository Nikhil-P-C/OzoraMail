// Demo data for MockBackend. All names, companies and addresses are fictional.
#include "backend/MockBackend.h"

namespace om {

Thread& MockBackend::addThread(const std::string& subject, Category cat, std::initializer_list<const char*> labels) {
    m_threads.push_back(Thread{});
    Thread& t = m_threads.back();
    t.s.id = "T" + std::to_string(m_nextId++);
    t.s.subject = subject; t.s.category = cat;
    for (const char* l : labels) t.s.labels.insert(l);
    return t;
}

Message& MockBackend::addMsg(Thread& t, const Person& from, std::vector<Person> to, int minutesAgo, const std::string& body, bool unread) {
    Message m; m.id = "M" + std::to_string(m_nextId++); m.from = from; m.to = std::move(to);
    m.date = time::now() - (time::Epoch)minutesAgo * 60; m.body = body; m.unread = unread;
    m.subject = t.messages.empty() ? t.s.subject : "Re: " + t.s.subject;
    t.messages.push_back(m);
    return t.messages.back();
}

void MockBackend::seed() {
    const Person ME = me();
    const Person priya{"Priya Nair", "priya.nair@moonlit.studio"}, daniel{"Daniel Okafor", "daniel@okafor.io"}, mei{"Mei Tanaka", "mei.tanaka@kumo.jp"},
        mom{"Mum", "meera.vale@homemail.com"}, leo{"Leo Brandt", "leo@brandt-design.de"}, sofia{"Sofia Marquez", "sofia.m@northwind.co"},
        orbit{"Orbit Bank", "alerts@orbitbank.com"}, lumen{"Lumen Travel", "bookings@lumentravel.com"}, stream{"StreamBox", "offers@streambox.tv"},
        loop{"Loop", "notify@loop-social.com"}, devhub{"DevHub", "noreply@devhub.io"}, forum{"Pixel Forum", "digest@pixelforum.net"},
        cafe{"Kettle & Co.", "hello@kettleandco.cafe"}, hr{"People Ops", "people@moonlit.studio"}, ravi{"Ravi Shankar", "ravi@shankar.dev"},
        gym{"Ironworks Gym", "members@ironworks.fit"}, news{"The Daily Byte", "editor@dailybyte.news"}, hana{"Hana Ito", "hana.ito@kumo.jp"};
    m_contacts = {priya, daniel, mei, mom, leo, sofia, ravi, hana, hr, {"Tomás Rivera", "tomas@rivera.co"}, {"Aisha Khan", "aisha.khan@northwind.co"}, {"Oliver Grant", "oliver@grant.uk"}};

    m_userLabels = {{"L_work", "Work", false, hex(0x4285F4)}, {"L_travel", "Travel", false, hex(0x0F9D58)}, {"L_finance", "Finance", false, hex(0xF4B400)},
                    {"L_family", "Family", false, hex(0xE91E63)}, {"L_projects", "Projects", false, hex(0x9C27B0)}};
    for (auto& l : m_userLabels) l.system = false;

    // ---------------------------------------------------------------- Primary ----------------------------------------
    {   Thread& t = addThread("Playtest feedback - level 7 is too hard", Category::Primary, {"INBOX", "L_work", "L_projects"});
        addMsg(t, ME, {priya}, 60 * 30, "Hi Priya,\n\nDid you get a chance to run the new build with the testers? I want to lock the difficulty curve before Friday.\n\nThanks,\nAria");
        addMsg(t, priya, {ME}, 60 * 5,
               "Hey Aria!\n\nYes - we ran 12 sessions yesterday. Summary:\n\n  * Levels 1-6: smooth, completion rate 94%\n  * Level 7: only 41% finish; most drop at the falling platforms\n  * Level 9: boss reads as unfair on the first phase\n\nThe full spreadsheet is attached. I think we should widen the second ledge by about 80px and give the saw a slower start.\n\nWant to sync tomorrow at 11?\n\nPriya\n\nOn Tue, Dec 1, 2026 at 6:30 PM Aria Vale <aria@ozora.mail> wrote:\n> Hi Priya,\n>\n> Did you get a chance to run the new build with the testers? I want to lock the difficulty curve before Friday.\n>\n> Thanks,\n> Aria",
               true).attachments = {{"playtest-results-dec.xlsx", "application/vnd.ms-excel", 184320}, {"level7-heatmap.png", "image/png", 912384}};
        t.s.important = true; refresh(t); }
    {   Thread& t = addThread("Lunch Saturday? New ramen place", Category::Primary, {"INBOX", "L_family"});
        addMsg(t, mom, {ME}, 60 * 3, "Hello beta,\n\nYour father and I are going to try the new ramen place near the station on Saturday. Will you join us? We could go around 1.\n\nLove,\nMum", true);
        t.s.important = true; refresh(t); }
    {   Thread& t = addThread("Re: Q4 roadmap draft", Category::Primary, {"INBOX", "L_work"});
        addMsg(t, daniel, {ME, priya}, 60 * 52, "Team,\n\nHere is my first pass at the Q4 roadmap. Main themes:\n\n1. Ship the level editor beta\n2. Multiplayer prototype (two players, one level)\n3. Accessibility pass on all menus\n\nPlease add comments directly in the doc by Thursday.\n\nDaniel");
        addMsg(t, priya, {daniel, ME}, 60 * 40, "Looks good. I'd move accessibility earlier - it blocks the store listing.");
        addMsg(t, ME, {daniel, priya}, 60 * 26, "Agree with Priya. I can take the menu audit if Daniel handles the audio captions.");
        addMsg(t, daniel, {ME, priya}, 60 * 8, "Deal. I've updated the doc and moved accessibility to October. Marking this thread as resolved unless anyone objects.\n\nOn Wed, Dec 2, 2026 at 9:40 PM Aria Vale <aria@ozora.mail> wrote:\n> Agree with Priya. I can take the menu audit if Daniel handles the audio captions.", true);
        t.s.important = true; refresh(t); }
    {   Thread& t = addThread("Your flight to Kyoto - check-in opens soon", Category::Primary, {"INBOX", "L_travel"});
        addMsg(t, lumen, {ME}, 60 * 20, "Hi Aria,\n\nYour trip is almost here! Online check-in opens 24 hours before departure.\n\nBooking reference: KX7-PQ29\nOutbound: Thu, Dec 17 - Mumbai (BOM) 02:15 -> Osaka (KIX) 15:40\nReturn: Thu, Dec 24 - Osaka (KIX) 11:05 -> Mumbai (BOM) 18:30\nPassenger: Aria Vale\n\nTip: download your boarding pass to your phone before you head to the airport.\n\nSafe travels,\nLumen Travel",
               true).attachments = {{"e-ticket-KX7PQ29.pdf", "application/pdf", 245760}};
        t.s.important = true; refresh(t); }
    {   Thread& t = addThread("Invoice #2043 from Brandt Design", Category::Primary, {"INBOX", "L_finance"});
        addMsg(t, leo, {ME}, 60 * 27, "Hi Aria,\n\nAttached is the invoice for the icon set and the key art. Payment terms are 14 days. Let me know if you need anything changed.\n\nBest,\nLeo",
               false).attachments = {{"Invoice-2043.pdf", "application/pdf", 98304}}; refresh(t); }
    {   Thread& t = addThread("Portfolio review on Monday", Category::Primary, {"INBOX"});
        addMsg(t, sofia, {ME}, 60 * 75, "Hi Aria,\n\nWould Monday at 3 PM work for the portfolio review? I'll send a calendar invite if so. Please bring your three strongest case studies and be ready to talk through the trade-offs you made.\n\nSofia", true); refresh(t); }
    {   Thread& t = addThread("Welcome to the team handbook", Category::Primary, {"INBOX"});
        addMsg(t, hr, {ME}, 60 * 24 * 3, "Hello Aria,\n\nThe updated team handbook is now available. Highlights: new remote-work stipend, revised on-call rota, and a clearer process for requesting leave.\n\nPlease read it by the end of the month and acknowledge in the portal.\n\nPeople Ops"); refresh(t); }
    {   Thread& t = addThread("Can you review my PR?", Category::Primary, {"INBOX", "L_work"});
        addMsg(t, ravi, {ME}, 60 * 24 * 2 + 40, "Hey,\n\nWhen you have a minute, could you look at my PR for the swipe-gesture refactor? It touches the scroll physics so I'd love a second pair of eyes before I merge.\n\nhttps://devhub.io/ozora/mail/pull/218\n\nThanks!\nRavi"); refresh(t); }
    {   Thread& t = addThread("Photos from the weekend", Category::Primary, {"INBOX", "L_family"});
        addMsg(t, hana, {ME}, 60 * 24 * 4, "Aria!\n\nThe photos from the hike came out great. Here are my favourites - the sunrise one is my wallpaper now.\n\nHana", false).attachments = {{"IMG_2210.jpg", "image/jpeg", 3145728}, {"IMG_2224.jpg", "image/jpeg", 2621440}, {"IMG_2231.jpg", "image/jpeg", 2897152}};
        t.s.starred = true; t.messages.back().starred = true; refresh(t); }
    {   Thread& t = addThread("Thanks for the intro!", Category::Primary, {"INBOX"});
        addMsg(t, ME, {{"Tomás Rivera", "tomas@rivera.co"}}, 60 * 24 * 6 + 30, "Hi Tomás, meet Mei Tanaka - she runs the audio team at Kumo. I think you two should talk.");
        addMsg(t, mei, {ME, {"Tomás Rivera", "tomas@rivera.co"}}, 60 * 24 * 6, "Thanks for the intro, Aria! Tomás, happy to chat any day next week.");
        refresh(t); }
    {   Thread& t = addThread("Re: Playtest build 0.9.3 - crash on resume", Category::Primary, {"INBOX", "L_projects"});
        addMsg(t, mei, {ME}, 60 * 24 * 5, "Found a crash when resuming from the background on Android 14. Logcat attached.\n\nSteps:\n1. Open the level editor\n2. Press home\n3. Return after ~30 seconds\n\nThe app freezes on a black screen.", false).attachments = {{"logcat.txt", "text/plain", 40960}};
        addMsg(t, ME, {mei}, 60 * 24 * 5 - 180, "Thanks Mei - reproduced. The renderer is not recreated after the surface is lost. Fix going into 0.9.4.");
        refresh(t); }

    // ---------------------------------------------------------------- Promotions -------------------------------------
    {   Thread& t = addThread("50% off annual plans - ends tonight", Category::Promotions, {"INBOX"});
        addMsg(t, stream, {ME}, 60 * 2, "Hi Aria,\n\nOnly a few hours left to grab StreamBox annual at half price. Thousands of films, no ads, cancel any time.\n\nClaim the offer: https://streambox.tv/annual\n\nThe StreamBox Team", true); refresh(t); }
    {   Thread& t = addThread("Your free coffee is waiting", Category::Promotions, {"INBOX"});
        addMsg(t, cafe, {ME}, 60 * 9, "You've collected 9 of 10 stamps! One more latte and the next one is on us.\n\nSee you soon,\nKettle & Co.", true); refresh(t); }
    {   Thread& t = addThread("New month, new goals - 20% off memberships", Category::Promotions, {"INBOX"});
        addMsg(t, gym, {ME}, 60 * 24 * 2, "Hi Aria, make December count. Sign up for a 12-month membership before Sunday and save 20%."); refresh(t); }

    // ---------------------------------------------------------------- Social -----------------------------------------
    {   Thread& t = addThread("Hana and 3 others liked your photo", Category::Social, {"INBOX"});
        addMsg(t, loop, {ME}, 60 * 4, "Hana Ito, Leo Brandt and 2 others liked your photo \"Sunrise at Mt. Takao\".\n\nOpen Loop to see who else reacted.", true); refresh(t); }
    {   Thread& t = addThread("You have 2 new connection requests", Category::Social, {"INBOX"});
        addMsg(t, loop, {ME}, 60 * 30, "Tomás Rivera and Oliver Grant want to connect with you.\n\nAccept or ignore in the app.", false); refresh(t); }

    // ---------------------------------------------------------------- Updates ----------------------------------------
    {   Thread& t = addThread("Security alert: new sign-in from Pixel 9", Category::Updates, {"INBOX", "L_finance"});
        addMsg(t, orbit, {ME}, 60 * 6, "We noticed a new sign-in to your Orbit Bank account.\n\nDevice: Pixel 9\nLocation: Mumbai, India\nTime: today, 6:58 AM\n\nIf this was you, no action is needed. If not, secure your account immediately.\n\nOrbit Bank Security", true); refresh(t); }
    {   Thread& t = addThread("[ozora/mail] Pull request #218 merged", Category::Updates, {"INBOX", "L_work"});
        addMsg(t, devhub, {ME}, 60 * 11, "ravi-shankar merged pull request #218 into main.\n\n  swipe-gesture refactor (+312 -148)\n\nView it on DevHub: https://devhub.io/ozora/mail/pull/218", true); refresh(t); }
    {   Thread& t = addThread("Your receipt from Kettle & Co.", Category::Updates, {"INBOX", "L_finance"});
        addMsg(t, cafe, {ME}, 60 * 24 * 1 + 120, "Thanks for your order!\n\n1 x Oat latte      Rs 280\n1 x Almond croissant  Rs 190\nTotal            Rs 470", false).attachments = {{"receipt-8841.pdf", "application/pdf", 20480}}; refresh(t); }
    {   Thread& t = addThread("Your statement is ready", Category::Updates, {"INBOX", "L_finance"});
        addMsg(t, orbit, {ME}, 60 * 24 * 5 + 15, "Your November statement is ready to view in the Orbit Bank app. Statement balance: Rs 24,310.55.", false).attachments = {{"statement-nov-2026.pdf", "application/pdf", 327680}}; refresh(t); }

    // ---------------------------------------------------------------- Forums -----------------------------------------
    {   Thread& t = addThread("Pixel Forum - top threads this week", Category::Forums, {"INBOX"});
        addMsg(t, forum, {ME}, 60 * 14, "This week on Pixel Forum:\n\n  1. How do you handle coyote time on slopes?\n  2. Show your parallax setups\n  3. SDL3 GPU renderer on Mali - what works?\n\nJoin the conversation.", true); refresh(t); }
    {   Thread& t = addThread("The Daily Byte - Friday edition", Category::Forums, {"INBOX"});
        addMsg(t, news, {ME}, 60 * 24 * 1, "Good morning. Today: a new open font family, a compiler benchmark that surprised everyone, and the case for smaller apps.", false); refresh(t); }

    // ---------------------------------------------------------------- Other folders ----------------------------------
    {   Thread& t = addThread("Re: Contract draft v2", Category::Primary, {"SENT", "L_work"});
        addMsg(t, ME, {{"Aisha Khan", "aisha.khan@northwind.co"}}, 60 * 24 * 3 + 50, "Hi Aisha,\n\nThanks for the quick turnaround. I've accepted your edits to sections 3 and 5 and left a comment on the payment schedule.\n\nBest,\nAria", false).attachments = {{"contract-v2.docx", "application/msword", 73728}};
        refresh(t); }
    {   Thread& t = addThread("Happy birthday!", Category::Primary, {"SENT", "L_family"});
        addMsg(t, ME, {mom}, 60 * 24 * 8, "Happy birthday, Mum! Called twice but couldn't get through - dinner on Sunday is on me."); refresh(t); }
    {   Thread& t = addThread("Congratulations - you've won!!!", Category::Promotions, {"SPAM"});
        addMsg(t, {"Prize Desk", "claim@lucky-prizes.xyz"}, {ME}, 60 * 24 * 1 + 10, "Dear winner, you have been selected to receive a cash prize. Click the link and enter your bank details to claim.", true); refresh(t); }
    {   Thread& t = addThread("Old newsletter - October", Category::Forums, {"TRASH"});
        addMsg(t, news, {ME}, 60 * 24 * 40, "Last month's issue of The Daily Byte."); refresh(t); }
    {   Thread& t = addThread("Standup notes - Thursday", Category::Primary, {"INBOX"});
        addMsg(t, priya, {ME}, 60 * 24 * 7, "Standup notes:\n- editor: inspector panel done\n- game: wall-jump bug fixed\n- infra: CI cache cut build time to 7 min"); t.s.snoozedUntil = time::now() + 3600 * 20; t.s.labels.erase(sys::INBOX); refresh(t); }

    // a draft (shows in Drafts)
    {   Draft d; d.id = "D1"; d.from = ME; d.to = {daniel}; d.subject = "Roadmap thoughts"; d.body = "Daniel - a couple of thoughts on the roadmap before the meeting:\n\n";
        saveDraft(d); }

    // mark stars/important defaults
    for (Thread& t : m_threads) { if (t.s.date == 0) refresh(t); }
    for (Thread& t : m_threads) {
        if (t.s.subject == "Invoice #2043 from Brandt Design") { t.s.starred = true; if (!t.messages.empty()) t.messages.back().starred = true; }
        refresh(t);
    }
    m_recent = {"from:priya has:attachment", "is:unread newer_than:7d", "invoice"};
    ++m_rev;
}

} // namespace om
