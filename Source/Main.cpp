#include <juce_gui_extra/juce_gui_extra.h>
#include "UI/MainComponent.h"
#include "UI/StartupSplash.h"
#include "UI/Appliance.h"
#include "Project/LegacyNames.h"

class HachiStudioApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    // Plugin scanning runs Hachi Studio again as a helper process, which must be allowed to start.
    bool moreThanOneInstanceAllowed() override
    {
        // The plugin scanner, and debug snapshots (so they can run beside an open Hachi Studio).
        const auto args = getCommandLineParameters();
        return args.contains("PluginScan") || args.contains("--snapshot") || args.contains("--splash-frames");
    }

    void initialise(const juce::String& commandLine) override
    {
        if (te::PluginManager::startChildProcessPluginScan(commandLine))
            return;   // this is the scan helper: no window


        juce::LookAndFeel::setDefaultLookAndFeel(&lookAndFeel);

        const auto arguments = getCommandLineParameterArray();
       #if JUCE_DEBUG
        // Dev aid: --splash-frames <folder> draws the opening animation to PNGs and quits.
        if (const int i = arguments.indexOf("--splash-frames"); i >= 0)
        {
            writeSplashFrames(juce::File::getCurrentWorkingDirectory().getChildFile(arguments[i + 1]));
            quit();
            return;
        }
       #endif

        if (arguments.contains("--snapshot") || arguments.contains("--diagnose"))
            openMainWindow();
        else if (bringFilesFromOldName())
        {
            splash = std::make_unique<StartupSplash>();
            splash->onWhite = [this]
            {
                openMainWindow();
                splash->dissolve();
            };
            splash->onFinished = [this] { splash = nullptr; };
            splash->show();
        }
    }

    void openMainWindow()
    {
        mainWindow = std::make_unique<MainWindow>(getApplicationName());
       #if JUCE_DEBUG
        const auto args = getCommandLineParameterArray();
        if (args.contains("--snapshot"))
            if (auto* content = dynamic_cast<MainComponent*>(mainWindow->getContentComponent()))
                content->runDebugSnapshot(args);
        if (args.contains("--diagnose"))
            if (auto* content = dynamic_cast<MainComponent*>(mainWindow->getContentComponent()))
                content->runDiagnostics();
       #endif
    }

    void shutdown() override
    {
        splash = nullptr;
        mainWindow = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    }

    void systemRequestedQuit() override
    {
        if (mainWindow == nullptr)
        {
            quit();
            return;
        }
        if (auto* content = dynamic_cast<MainComponent*>(mainWindow->getContentComponent()))
            content->requestQuit([] { JUCEApplication::getInstance()->quit(); });
        else
            quit();
    }

    /** The app's earlier name had its own settings, presets and songs folder. False if they
        can't be brought over now: it says why, then quits. */
    bool bringFilesFromOldName()
    {
        const auto folders = LegacyNames::Folders::standard();
        if (!LegacyNames::needsMigration(folders))
            return true;
        juce::String problem;
        if (LegacyNames::isOldAppRunning())
            problem = "8track is now Hachi Studio. Save your song and quit 8track, then open Hachi Studio again to bring your songs and settings over.";
        else if (const auto result = LegacyNames::migrate(folders); result.failed())
            problem = result.getErrorMessage() + "\n\nNothing has been lost. Fix this and open Hachi Studio again.";
        if (problem.isEmpty())
            return true;
        juce::AlertWindow::showAsync(juce::MessageBoxOptions().withIconType(juce::MessageBoxIconType::WarningIcon)
                                         .withTitle("Hachi Studio").withMessage(problem).withButton("Quit", 1),
                                     [](int) { JUCEApplication::getInstance()->quit(); });
        return false;
    }

   #if JUCE_DEBUG
    static void writeSplashFrames(const juce::File& folder)
    {
        folder.createDirectory();
        for (int ms = 0; ms <= 1700; ms += 100)
        {
            juce::Image image(juce::Image::RGB, StartupSplash::kWidth, StartupSplash::kHeight, true);
            {
                juce::Graphics g(image);
                StartupSplash::paintFrame(g, image.getBounds().toFloat(), ms / 1000.0);
            }
            const auto file = folder.getChildFile("splash-" + juce::String(ms).paddedLeft('0', 4) + ".png");
            file.deleteFile();
            juce::FileOutputStream stream(file);
            juce::PNGImageFormat().writeImageToStream(image, stream);
        }
    }
   #endif

    void anotherInstanceStarted(const juce::String&) override {}

    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow(const juce::String& name)
            : DocumentWindow(name, Theme::bg, DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar(true);
            setContentOwned(new MainComponent(), true);
            setResizable(true, true);
            setResizeLimits(1270, 640, 10000, 10000);
            centreWithSize(getWidth(), getHeight());
            setVisible(true);
            if (Appliance::isOn())
            {
                setResizeLimits(1024, 600, 10000, 10000);   // small laptop screens
                juce::Desktop::getInstance().setKioskModeComponent(this, false);
            }
        }

        void closeButtonPressed() override
        {
            JUCEApplication::getInstance()->systemRequestedQuit();
        }

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
    };

private:
    DawLookAndFeel lookAndFeel;
    std::unique_ptr<MainWindow> mainWindow;
    std::unique_ptr<StartupSplash> splash;
};

START_JUCE_APPLICATION(HachiStudioApplication)
