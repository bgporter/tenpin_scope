// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "MainComponent.h"
#include "controller/midiController.h"
#include "controller/midiSupport.h"
#include "mainWindow.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "utility/logger.h"
#include "view/lookAndFeel.h"
#include "view/nativePrompt.h"

//==============================================================================
class _10PinScopeApplication final : public juce::JUCEApplication,
                                     public juce::Timer
{
public:
    //==============================================================================
    _10PinScopeApplication () {}

    // We inject these as compile definitions from the CMakeLists.txt
    // If you've enabled the juce header with `juce_generate_juce_header(<thisTarget>)`
    // you could `#include <JuceHeader.h>` and use `ProjectInfo::projectName` etc. instead.
    const juce::String getApplicationName () override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion () override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed () override { return true; }

    void timerCallback () override
    {
        // Null when initialise() returned early (--quitAfterTests, or no Windows MIDI Services).
        if (appContext == nullptr)
            return;

        PersistentContext pc { *appContext };
        if (pc.canUndo () && !pc.dragging)
        {
            pc.save (getConfigPath ());
            DBG ("Saved prefs file: " << getConfigPath ().getFullPathName ());
            INFO_ ("Prefs file updated");
        }
    }

    //==============================================================================
    void initialise (const juce::String& commandLine) override
    {
        // This method is where you should put your application's initialisation code..
        initializeLogger ();

#if RUN_UNIT_TESTS
        LogWriter::enableLogging (false);
        const auto testResults = TestSuite::runAllTestsWithResults (commandLine);
        LogWriter::enableLogging (true);

        if (!testResults.continueRunning)
        {
            // --quitAfterTests: report the results through the exit code and
            // exit without building the app. shutdown() must cope with
            // everything below never having been created.
            setApplicationReturnValue (testExitCode (testResults));
            quit ();
            return;
        }
#endif

#if JUCE_WINDOWS
        // ahead of the window and the controller, so that nobody sees every device listed as MIDI 1.0
        if (const auto problem = midiSupport::check (); problem != midiSupport::Problem::none)
        {
            const auto message = midiSupport::messageFor (problem);
            const auto link    = midiSupport::linkFor (problem);
            ERROR_ ((message + " " + link.address).replace ("\n", " ").trim ());
            setApplicationReturnValue (noMidiServicesExitCode);
            nativePrompt::tell ("MIDI 2.0 isn't available on this PC", message, link.text, link.address, "Quit",
                                [] { quit (); });
            return;
        }
#endif

        initializeAppContext ();
        PersistentContext pc { *appContext };
        // Capture before MainWindow construction overwrites pc.windowState via
        // MainWindow::resized() / moved() callbacks.
        const juce::String savedWindowState = pc.windowState;

#if JUCE_DEBUG
        // in debug builds, we want to log everything.
        LogWriter::setLogLevel (LogWriter::Level::trace);
#else
        // in release builds, we want to log at the level specified in the prefs file.
        LogWriter::setLogLevel (pc.logLevel);
#endif

        lookAndFeel = std::make_unique<_10PinLookAndFeel> (*appContext, getBaseDataPath ().getChildFile ("Palettes"));
        juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());

        midiController = std::make_unique<MidiController> (getApplicationName (), *appContext);

        mainWindow = std::make_unique<MainWindow> (getApplicationName (), *appContext);
        mainWindow->restoreWindowStateFromString (savedWindowState);
        mainWindow->onOpenCapture = [this] (const scope::SavedCapture& saved, const juce::String& name)
        { midiController->openCapture (saved, name); };
        mainWindow->onCloseSavedCapture = [this] { midiController->closeCapture (); };
        // Each timer callback we'll see if the prefs file needs to be flushed to disk
        startTimer (1000);
    }

    juce::File getBaseDataPath ()
    {
        juce::String appName { getApplicationName () };
        juce::File basePath {
            juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (appName)
        };
        if (!basePath.exists ())
        {
            auto ok = basePath.createDirectory ();
            if (!ok)
            {
                jassertfalse;
                return {};
                // !!! handle properly
            }
        }
        return basePath;
    }

    juce::File getLogPath ()
    {
        auto base { getBaseDataPath () };
        if (base == juce::File {})
            return {};
        return base.getChildFile (getApplicationName () + ".log");
    }

    void initializeLogger ()
    {
        LogWriter::init (getLogPath ());
        INFO_ ("==============================================");
        INFO_ ({
            {     "msg",                                               "STARTING" },
            {    "time", juce::Time::getCurrentTime ().formatted (kLogTimeFormat) },
            { "version",                                 getApplicationVersion () },
            {   "build",                      juce::String (TENPIN_BUILD_NUMBER) }
        });
    }

    juce::File getConfigPath ()
    {
        auto base { getBaseDataPath () };
        if (base == juce::File {})
            return {};
        return base.getChildFile (getApplicationName () + ".prefs");
    }

    void initializeAppContext ()
    {
        appContext = std::make_unique<AppContext> (getConfigPath ());
        appContext->setUndoManager (&undoManager);
        appContext->clearUndoHistory ();
    }

    void shutdown () override
    {
        // stop the timer that keeps the prefs file updated...
        stopTimer ();
        // ...and call the timer callback to ensure the prefs file is saved if needed.
        timerCallback ();

        // devices would go on sending updates for subscriptions nobody holds, and keep a MUID nobody answers to
        if (midiController != nullptr)
            midiController->quitCi ();

        // the window goes first, as it came last: while its event list still listens, the controller's teardown would
        // have it lay out every captured row again
        mainWindow     = nullptr; // (deletes our window)
        midiController = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        lookAndFeel = nullptr;
        appContext  = nullptr;

        // Logger goes last: the final prefs save and teardown above may log.
        INFO_ ({
            {  "msg",                                               "SHUTDOWN" },
            { "time", juce::Time::getCurrentTime ().formatted (kLogTimeFormat) }
        });
        LogWriter::shutdown ();
    }

    //==============================================================================
    void systemRequestedQuit () override
    {
        // This is called when the app is being asked to quit: you can ignore this
        // request and let the app carry on running, or call quit() to allow the app to close.
        if (mainWindow != nullptr)
            mainWindow->requestQuit ([] { JUCEApplication::quit (); });
        else
            quit ();
    }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        // When another instance of the app is launched while this one is running,
        // this method is invoked, and the commandLine parameter tells you what
        // the other instance's command-line arguments were.
        juce::ignoreUnused (commandLine);
    }

private:
    /// Process exit code when Windows MIDI Services can't be used. A --quitAfterTests run has 0 to 2.
    static constexpr int noMidiServicesExitCode { 3 };

    /// Timestamp format for the STARTING and SHUTDOWN log entries.
    static constexpr const char* kLogTimeFormat { "%d %b %Y %H:%M:%S %Z" };

#if RUN_UNIT_TESTS
    /**
     * @brief Process exit code for a --quitAfterTests run:
     * 0 = all tests passed, 1 = at least one failure, 2 = no tests ran
     * (e.g. --disableTests, or a Release build without --enableTests).
     */
    static int testExitCode (const TestSuite::RunResults& results)
    {
        if (results.numTestsRun == 0)
            return 2;
        return results.numFailures > 0 ? 1 : 0;
    }
#endif

    juce::UndoManager undoManager;
    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<AppContext> appContext;
    std::unique_ptr<MidiController> midiController;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
};

//==============================================================================
// This macro generates the main() routine that launches the app.
START_JUCE_APPLICATION (_10PinScopeApplication)
