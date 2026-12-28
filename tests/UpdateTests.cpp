#include "../src/SettingsPages.h"
#include "../src/UpdateNotice.h"

#include <functional>

/** Finding out about newer versions. Nothing here goes on the internet. */
class UpdateTests final : public juce::UnitTest
{
public:
    UpdateTests() : UnitTest ("Updates", "TrackNest") {}

    void initialise() override
    {
        folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("TrackNest Update Tests", {});
        folder.createDirectory();
    }

    void shutdown() override        { folder.deleteRecursively(); }

    void runTest() override
    {
        testVersions();
        testReleases();
        testFiles();
        testWhenToCheck();
        testAnswers();
        testNotice();
        testSettings();
       #if JUCE_WINDOWS
        testRequests();
        testWaiting();
       #endif
    }

private:
    static constexpr auto kRepository = "https://github.com/grogas7/TrackNest";

    static juce::String describe (const juce::String& tag)
    {
        return "{ \"tag_name\": \"" + tag + "\", \"html_url\": \"" + kRepository + "/releases/tag/" + tag + "\" }";
    }

    static ReleaseRequest::Answer answer (const juce::String& tag)      { return { 200, false, describe (tag) }; }

    /** A checker with preferences of its own, which would find its answers in a file. */
    struct Fixture
    {
        explicit Fixture (const juce::File& parent, const juce::String& version = "0.1.2", const juce::URL& address = {})
            : folder (parent.getNonexistentChildFile ("Preferences", {})),
              file (folder.getChildFile ("latest.json")),
              preferences ((folder.createDirectory(), folder)),
              updates (preferences, address.isEmpty() ? juce::URL (file) : address, version)
        {
        }

        /** As if the last check had been some time ago. */
        void setLastCheck (double hoursAgo, const juce::String& version = "0.1.2")
        {
            preferences.setLatestRelease ({ juce::Time::getCurrentTime() - juce::RelativeTime::hours (hoursAgo), version, {} });
        }

        juce::File folder, file;
        Preferences preferences;
        UpdateChecker updates;
    };

    //==============================================================================
    void testVersions()
    {
        const auto compare = [] (const juce::String& a, const juce::String& b)
        {
            const auto first = ReleaseVersion::parse (a), second = ReleaseVersion::parse (b);
            return first.has_value() && second.has_value() ? std::make_optional (first->compareTo (*second)) : std::nullopt;
        };

        beginTest ("Versions are compared as numbers, not as text");

        const std::pair<const char*, const char*> ordered[] = {
            { "v0.1.2", "0.1.10" }, { "0.1.2", "v0.1.3" }, { "0.9.9", "0.10.0" }, { "0.99.99", "1.0.0" }, { "0.1.9", "0.2" },
            // A version that is not finished comes before the one that is, in the order of semver.org.
            { "1.0.0-alpha", "1.0.0-alpha.1" }, { "1.0.0-alpha.1", "1.0.0-alpha.beta" }, { "1.0.0-alpha.beta", "1.0.0-beta" },
            { "1.0.0-beta", "1.0.0-beta.2" }, { "1.0.0-beta.2", "1.0.0-beta.11" }, { "1.0.0-beta.11", "1.0.0-rc.1" }, { "1.0.0-rc.1", "1.0.0" },
            { "0.1.2", "0.1.3-beta" }, { "0.1.3-beta", "0.1.3" }, { "1.0.0-x-7", "1.0.0-x-8" },
            { "1.0.0-99999999999999999998", "1.0.0-99999999999999999999" }, { "1.0.0-9", "1.0.0-0000000000000010" } };

        for (const auto& [older, newer] : ordered)
        {
            const auto both = juce::String (older) + " and " + newer;
            expect (compare (older, newer).value_or (0) < 0, both);
            expect (compare (newer, older).value_or (0) > 0, both + ", the other way round");
        }

        for (const auto& [a, b] : { std::pair { "v0.1.2", "0.1.2" }, { "V1.0.0", "1.0.0" }, { "0.2", "0.2.0" }, { "1", "1.0.0" },
                                    { " 0.1.2\n", "0.1.2" }, { "0.1.2+build.5", "0.1.2+build.6" }, { "1.0.0-beta.2+5", "1.0.0-beta.2" } })
            expect (compare (a, b) == 0, juce::String (a).trim() + " and " + b);

        beginTest ("What is not a version is nothing");

        for (const auto* text : { "", "v", "latest", "nightly-2026", "1.2.3.4", "1..2", "1.2.", ".1.2", "1.2.x", "1.2.3-", "1.2.3-beta..1",
                                  "1.2.3-beta!", "-1.2.3", "1.2.3 beta", "vv1.2.3", "0x10.1.0", "99999999999.0.0" })
            expect (! ReleaseVersion::parse (text).has_value(), juce::String ("\"") + text + "\"");

        beginTest ("The app's own version is one");
        const auto own = ReleaseVersion::parse (JUCE_APPLICATION_VERSION_STRING);
        expect (own.has_value() && own->toString() == JUCE_APPLICATION_VERSION_STRING);
        expectEquals (ReleaseVersion::parse ("v1.0.0-rc.1+abc").value_or (ReleaseVersion()).toString(), juce::String ("1.0.0-rc.1"));
    }

    void testReleases()
    {
        beginTest ("GitHub's description of a release is read");
        const auto release = AppRelease::parse (R"json({
            "url": "https://api.github.com/repos/grogas7/TrackNest/releases/1", "id": 1, "draft": false, "prerelease": false,
            "html_url": "https://github.com/grogas7/TrackNest/releases/tag/v0.1.10", "tag_name": "v0.1.10", "name": "TrackNest 0.1.10",
            "author": { "login": "someone", "html_url": "https://github.com/someone" },
            "assets": [ { "name": "TrackNest-Setup-0.1.10.exe", "size": 8274612 } ],
            "body": "Notes with \"quotes\", \u00e4 and\r\nlines" })json", kRepository);
        expect (release.has_value());
        expectEquals (release.value_or (AppRelease()).version, juce::String ("0.1.10"));
        expectEquals (release.value_or (AppRelease()).page, kRepository + juce::String ("/releases/tag/v0.1.10"));
        expect (release.has_value() && release->isNewerThan ("0.1.2"));
        expect (release.has_value() && ! release->isNewerThan ("0.1.10") && ! release->isNewerThan ("0.2.0"));
        expect (release.has_value() && ! release->isNewerThan ("something"), "compared with nonsense");

        beginTest ("Anything else is nothing");
        const auto nested = juce::String::repeatedString ("[", 100000);

        for (const auto& text : { juce::String(), juce::String ("null"), juce::String ("[]"), juce::String ("{}"), juce::String ("\"v0.1.3\""),
                                  juce::String ("<html><body>Log in to the hotel's network</body></html>"), describe ("v0.1.3").dropLastCharacters (5),
                                  juce::String ("{ \"message\": \"Not Found\" }"), juce::String ("{ \"tag_name\": null }"),
                                  juce::String ("{ \"tag_name\": 3 }"), juce::String ("{ \"tag_name\": [ \"v0.1.3\" ] }"),
                                  juce::String ("[ { \"tag_name\": \"v0.1.3\" } ]"), describe ("latest"), nested, "{ \"a\": " + nested })
            expect (! AppRelease::parse (text, kRepository).has_value(), text.substring (0, 60));

        beginTest ("The browser is only sent to the repository's own releases");
        const auto latest = kRepository + juce::String ("/releases/latest");

        for (const auto* page : { "", "https://example.com/releases/tag/v0.1.3", "http://github.com/grogas7/TrackNest/releases/tag/v0.1.3",
                                  "https://github.com/grogas7/TrackNest.evil/releases/", "https://github.com/grogas7/TrackNest/releases/../../../other",
                                  "https://github.com.example.com/grogas7/TrackNest/releases/", "file:///C:/Windows/System32/calc.exe", "calc.exe" })
            expectEquals (AppRelease::getSafePage (page, kRepository), latest, page);

        const auto withoutPage = AppRelease::parse ("{ \"tag_name\": \"v0.1.3\" }", kRepository);
        expectEquals (withoutPage.value_or (AppRelease()).page, latest, "without an address");
    }

    void testFiles()
    {
        beginTest ("The answer can come from a file");
        const auto file = folder.getChildFile ("an answer.json");
        expect (file.replaceWithText (describe ("v9.9.9")));
        const auto found = ReleaseRequest (juce::URL (file)).get();
        expect (found.status == 200 && found.body == describe ("v9.9.9"));
        expectEquals (ReleaseRequest (juce::URL (folder.getChildFile ("missing.json"))).get().status, 0);
    }

    //==============================================================================
    void testWhenToCheck()
    {
        const auto checks = [this] (const std::function<void (Fixture&)>& prepare)
        {
            Fixture f (folder);
            prepare (f);
            f.updates.checkAtStart();
            return f.updates.isChecking();
        };

        beginTest ("At the start it asks at most once a day");
        expect (checks ([] (auto&) {}), "never before");
        expect (! checks ([] (auto& f) { f.setLastCheck (0.0); }), "just now");
        expect (! checks ([] (auto& f) { f.setLastCheck (23.9); }), "less than a day ago");
        expect (checks ([] (auto& f) { f.setLastCheck (24.1); }), "more than a day ago");
        expect (checks ([] (auto& f) { f.setLastCheck (-2.0); }), "in the future, so the clock was changed");
        expect (! checks ([] (auto& f) { f.updates.setEnabled (false); }), "switched off");

        beginTest ("And once in a session, however it went");
        Fixture f (folder);
        f.updates.checkAtStart();
        expect (f.updates.isChecking());
        f.updates.handleAnswer ({});
        f.updates.checkAtStart();
        expect (! f.updates.isChecking());

        beginTest ("But whenever the user wants it to");
        f.setLastCheck (0.0);
        f.updates.setEnabled (false);
        f.updates.check();
        expect (f.updates.isChecking());
        f.updates.check();
        expect (f.updates.isChecking(), "twice is no more than once");
    }

    void testAnswers()
    {
        Fixture f (folder);
        auto& updates = f.updates;

        beginTest ("A newer version is remembered");
        expect (! updates.getUpdate().has_value() && updates.getLastCheck() == juce::Time());
        updates.handleAnswer (answer ("v0.1.10"));
        expectEquals (updates.getUpdate().value_or (AppRelease()).version, juce::String ("0.1.10"));
        expectEquals (updates.getUpdateToAnnounce().value_or (AppRelease()).page, kRepository + juce::String ("/releases/tag/v0.1.10"));
        expect (std::abs ((juce::Time::getCurrentTime() - updates.getLastCheck()).inSeconds()) < 10.0);
        const auto checked = updates.getLastCheck();

        {
            Preferences again (f.folder);
            expect (UpdateChecker (again, {}, "0.1.2").getUpdateToAnnounce().has_value(), "the next time the app starts");
            expect (! UpdateChecker (again, {}, "0.1.10").getUpdate().has_value(), "but not once it is installed");
            expect (! UpdateChecker (again, {}, "0.2.0").getUpdate().has_value(), "nor something newer");
        }

        beginTest ("A check that fails changes nothing but says why");

        for (const auto& [failure, reason] : { std::pair { ReleaseRequest::Answer {}, "reached" },
                                               { ReleaseRequest::Answer { 404, false, "{ \"message\": \"Not Found\" }" }, "404" },
                                               { ReleaseRequest::Answer { 500, false, describe ("v5.0.0") }, "500" },
                                               { ReleaseRequest::Answer { 403, true, "{}" }, "Too many" },
                                               { ReleaseRequest::Answer { 200, false, "<html></html>" }, "understood" } })
        {
            updates.handleAnswer (failure);
            expect (updates.getProblem().contains (reason), updates.getProblem());
            expect (! updates.isChecking());
            expectEquals (updates.getUpdate().value_or (AppRelease()).version, juce::String ("0.1.10"));
            expect (updates.getLastCheck() == checked, "so the next start tries again");
        }

        updates.handleAnswer (answer ("v0.1.10"));
        expect (updates.getProblem().isEmpty(), "until one works");

        beginTest ("A dismissed version is not announced again, but the next one is");
        updates.dismissUpdate();
        expect (! updates.getUpdateToAnnounce().has_value());
        expect (updates.getUpdate().has_value(), "the settings still know");
        updates.handleAnswer (answer ("v0.1.10"));
        expect (! updates.getUpdateToAnnounce().has_value(), "after another check");

        {
            Preferences again (f.folder);
            expect (! UpdateChecker (again, {}, "0.1.2").getUpdateToAnnounce().has_value(), "after another start");
        }

        updates.handleAnswer (answer ("v0.1.11"));
        expect (updates.getUpdateToAnnounce().has_value());

        beginTest ("Nothing is announced while it is switched off");
        updates.setEnabled (false);
        expect (! updates.getUpdateToAnnounce().has_value() && updates.getUpdate().has_value());
        updates.setEnabled (true);
        expect (updates.getUpdateToAnnounce().has_value());

        beginTest ("The same or an older version is no update");
        updates.handleAnswer (answer ("v0.1.2"));
        expect (! updates.getUpdate().has_value());
        updates.handleAnswer (answer ("v0.1.1"));
        expect (! updates.getUpdate().has_value());
    }

    //==============================================================================
    template <typename Type>
    static Type* find (juce::Component& parent, const std::function<bool (Type&)>& isIt)
    {
        for (auto* child : parent.getChildren())
        {
            if (auto* found = dynamic_cast<Type*> (child); found != nullptr && isIt (*found))
                return found;

            if (auto* found = find<Type> (*child, isIt))
                return found;
        }

        return nullptr;
    }

    static juce::TextButton* findButton (juce::Component& parent, const juce::String& name)
    {
        return find<juce::TextButton> (parent, [&] (auto& button) { return button.getButtonText() == name; });
    }

    static bool shows (juce::Component& parent, const juce::String& words)
    {
        return find<juce::Label> (parent, [&] (auto& label) { return label.getText().contains (words); }) != nullptr;
    }

    void testNotice()
    {
        beginTest ("The notice is there when there is something to say");
        Fixture f (folder);
        UpdateNotice notice (f.updates);
        expect (! notice.isVisible());
        f.updates.handleAnswer (answer ("v0.1.2"));
        notice.refresh();
        expect (! notice.isVisible());

        f.updates.handleAnswer (answer ("v0.1.3"));
        notice.refresh();
        expect (notice.isVisible());
        expectEquals (notice.getTitle(), juce::String ("Update available: v0.1.3"));
        expect (notice.getSmallestWidth() < notice.getBestWidth());

        auto* dismiss = findButton (notice, "Dismiss");
        expect (dismiss != nullptr && findButton (notice, "Download") != nullptr);

        if (dismiss != nullptr)
            dismiss->onClick();

        notice.refresh();
        expect (! notice.isVisible());
    }

    void testSettings()
    {
        beginTest ("The settings say how it went");
        Fixture f (folder);
        GeneralPage page (f.preferences, f.updates);
        page.setWidth (600);
        const auto handle = [&] (const ReleaseRequest::Answer& a) { f.updates.handleAnswer (a); f.updates.dispatchPendingMessages(); };
        const auto canDownload = [&] { auto* button = findButton (page, "Download"); return button != nullptr && button->isVisible(); };

        expect (shows (page, "You have 0.1.2") && shows (page, "never") && ! canDownload(), "before the first check");
        handle (answer ("v0.1.2"));
        expect (shows (page, "This is the latest version") && ! shows (page, "never") && ! canDownload(), "up to date");
        handle ({});
        expect (shows (page, "could not be reached") && ! canDownload(), "failed");
        handle (answer ("v0.1.3"));
        expect (shows (page, "Version 0.1.3 is available") && canDownload(), "newer");
        f.updates.dismissUpdate();
        f.updates.dispatchPendingMessages();
        expect (canDownload(), "also after dismissing it");

        beginTest ("The switch there works");
        auto* button = find<juce::ToggleButton> (page, [] (auto& b) { return b.getButtonText() == "Check for updates"; });
        expect (button != nullptr && button->getToggleState(), "on until it is switched off");

        if (button != nullptr)
        {
            button->setToggleState (false, juce::dontSendNotification);
            button->onClick();
        }

        expect (! f.updates.isEnabled());
        expect (! Preferences (f.folder).getChecksForUpdates(), "kept");
    }

   #if JUCE_WINDOWS
    //==============================================================================
    /** A web server on this computer that gives one answer, or takes the request and says nothing. */
    class Server final : private juce::Thread
    {
    public:
        explicit Server (juce::String whatToSay = {})
            : Thread ("Test server"), reply (std::move (whatToSay))
        {
            isListening = listener.createListener (0, "127.0.0.1");
            startThread();
        }

        ~Server() override
        {
            signalThreadShouldExit();
            hasFinished.signal();
            listener.close();
            stopThread (5000);
        }

        juce::URL getAddress() const        { return juce::URL ("http://127.0.0.1:" + juce::String (listener.getBoundPort()) + "/latest"); }

        bool isListening = false;
        juce::WaitableEvent hasRequest { true };
        juce::String request;

    private:
        void run() override
        {
            const std::unique_ptr<juce::StreamingSocket> connection (listener.waitForNextConnection());

            if (connection == nullptr)
                return;

            juce::String text;

            for (char letter = 0; ! text.endsWith ("\r\n\r\n") && connection->read (&letter, 1, true) == 1;)
                text += juce::String::charToString ((juce::juce_wchar) letter);

            request = text;
            hasRequest.signal();

            if (reply.isEmpty())
                hasFinished.wait (20000);
            else
                connection->write (reply.toRawUTF8(), (int) reply.getNumBytesAsUTF8());
        }

        const juce::String reply;
        juce::StreamingSocket listener;
        juce::WaitableEvent hasFinished { true };
    };

    static juce::String respond (const juce::String& status, const juce::String& body, const juce::String& headers = {})
    {
        return "HTTP/1.1 " + status + "\r\nContent-Type: application/json\r\nContent-Length: " + juce::String (body.getNumBytesAsUTF8())
                 + "\r\nConnection: close\r\n" + headers + "\r\n" + body;
    }

    void testRequests()
    {
        const auto ask = [this] (const juce::String& reply, juce::String* request = nullptr)
        {
            Server server (reply);
            expect (server.isListening);
            const auto found = ReleaseRequest (server.getAddress()).get();

            if (request != nullptr)
                *request = server.request;

            return found;
        };

        beginTest ("The request says which version is asking, and nothing else");
        juce::String request;
        const auto found = ask (respond ("200 OK", describe ("v0.1.3")), &request);
        expectEquals (found.status, 200);
        expectEquals (found.body, describe ("v0.1.3"));
        expect (request.startsWith ("GET /latest HTTP/1.1\r\n"), request);
        expect (request.contains ("User-Agent: " JUCE_APPLICATION_NAME_STRING "/" JUCE_APPLICATION_VERSION_STRING "\r\n"), request);

        for (const auto& line : juce::StringArray::fromLines (request.fromFirstOccurrenceOf ("\r\n", false, false).trim()))
            expect (juce::StringArray ({ "User-Agent", "Accept", "Host", "Connection", "Cache-Control", "Pragma" })
                        .contains (line.upToFirstOccurrenceOf (":", false, false), true), line);

        beginTest ("Errors are answers too");
        expectEquals (ask (respond ("404 Not Found", "{}")).status, 404);
        expectEquals (ask (respond ("500 Internal Server Error", "")).status, 500);
        const auto limited = ask (respond ("403 Forbidden", "{}", "x-ratelimit-remaining: 0\r\n"));
        expect (limited.status == 403 && limited.isRateLimited);
        expect (! ask (respond ("403 Forbidden", "{}", "X-RateLimit-Remaining: 12\r\n")).isRateLimited);
        expect (ask (respond ("429 Too Many Requests", "{}")).isRateLimited);
        expect (! AppRelease::parse (ask ("nonsense").body, kRepository).has_value(), "not a web server");

        beginTest ("An endless answer comes to an end");
        const auto large = ask (respond ("200 OK", juce::String::repeatedString (" ", 3 * 1024 * 1024) + describe ("v0.1.3")));
        expect (large.body.length() <= 1024 * 1024 && ! AppRelease::parse (large.body, kRepository).has_value());

        beginTest ("With nobody there, there is no answer");
        juce::URL gone;
        { Server server; gone = server.getAddress(); }
        expectEquals (ReleaseRequest (gone).get().status, 0);
    }

    void testWaiting()
    {
        beginTest ("Quitting does not wait for a server that says nothing");
        Server server;
        auto start = juce::Time::getMillisecondCounter();

        {
            Fixture f (folder, "0.1.2", server.getAddress());
            f.updates.check();
            expect (juce::Time::getMillisecondCounter() - start < 1000, "asking returns at once");
            expect (server.hasRequest.wait (10000), "it was asked");
            expect (f.updates.isChecking());

            GeneralPage page (f.preferences, f.updates);
            auto* button = findButton (page, "Check now");
            expect (shows (page, "Checking...") && button != nullptr && ! button->isEnabled(), "and the settings say so");
            start = juce::Time::getMillisecondCounter();
        }

        const auto elapsed = juce::Time::getMillisecondCounter() - start;
        expect (elapsed < 1000, juce::String (elapsed) + " ms");
    }
   #endif

    juce::File folder;
};

static UpdateTests updateTests;
