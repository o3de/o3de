/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/PlatformIncl.h>
#include <AzCore/Asset/AssetManagerComponent.h>
#include <AzCore/Component/ComponentApplication.h>
#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>
#include <AzCore/IO/Streamer/StreamerComponent.h>
#include <AzCore/Jobs/JobManagerComponent.h>
#include <AzCore/Memory/PoolAllocator.h>
#include <AzCore/Task/TaskGraphSystemComponent.h>
#include <AzCore/UserSettings/UserSettingsComponent.h>

#include <AzFramework/Asset/CustomAssetTypeComponent.h>

#include <AzToolsFramework/UI/PropertyEditor/PropertyManagerComponent.h>

#include <AzQtComponents/Components/StyledDockWidget.h>
#include <AzQtComponents/Components/O3DEStylesheet.h>
#include <AzQtComponents/Utilities/HandleDpiAwareness.h>
#include <AzQtComponents/Components/WindowDecorationWrapper.h>
#include "ComponentDemoWidget.h"

#include <AzCore/Memory/SystemAllocator.h>

#include <QApplication>
#include <QCommandLineParser>
#include <QEvent>
#include <QMainWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>

#include <cstdlib>
#include <iostream>
#include <optional>

const QString g_ui_1_0_SettingKey = QStringLiteral("useUI_1_0");

static void LogToDebug([[maybe_unused]] QtMsgType Type, [[maybe_unused]] const QMessageLogContext& Context, const QString& message)
{
    AZ::Debug::Platform::OutputToDebugger("Qt", message.toStdString().c_str());
    AZ::Debug::Platform::OutputToDebugger({}, "\n");
}

class CaptureInputFilter final : public QObject
{
    bool eventFilter(QObject*, QEvent* event) override
    {
        switch (event->type())
        {
        case QEvent::DragEnter:
        case QEvent::DragLeave:
        case QEvent::DragMove:
        case QEvent::Drop:
        case QEvent::InputMethod:
        case QEvent::Shortcut:
            return true;
        default:
            return event->isInputEvent();
        }
    }
};

/*
 * Sets up and tears down everything we need for an AZ::ComponentApplication.
 * This is required for the ReflectedPropertyEditorPage.
 */
class ComponentApplicationWrapper
{
public:
    explicit ComponentApplicationWrapper()
    {
        AZ::ComponentApplication::Descriptor appDesc;
        m_systemEntity = m_componentApp.Create(appDesc);

        m_componentApp.RegisterComponentDescriptor(AZ::AssetManagerComponent::CreateDescriptor());
        m_componentApp.RegisterComponentDescriptor(AZ::JobManagerComponent::CreateDescriptor());
        m_componentApp.RegisterComponentDescriptor(AZ::TaskGraphSystemComponent::CreateDescriptor());
        m_componentApp.RegisterComponentDescriptor(AZ::StreamerComponent::CreateDescriptor());
        m_componentApp.RegisterComponentDescriptor(AZ::UserSettingsComponent::CreateDescriptor());
        m_componentApp.RegisterComponentDescriptor(AzFramework::CustomAssetTypeComponent::CreateDescriptor());
        m_componentApp.RegisterComponentDescriptor(AzToolsFramework::Components::PropertyManagerComponent::CreateDescriptor());

        m_systemEntity->CreateComponent<AZ::AssetManagerComponent>();
        m_systemEntity->CreateComponent<AZ::JobManagerComponent>();
        m_systemEntity->CreateComponent<AZ::TaskGraphSystemComponent>();
        m_systemEntity->CreateComponent<AZ::StreamerComponent>();
        m_systemEntity->CreateComponent<AZ::UserSettingsComponent>();
        m_systemEntity->CreateComponent<AzFramework::CustomAssetTypeComponent>();
        m_systemEntity->CreateComponent<AzToolsFramework::Components::PropertyManagerComponent>();

        m_systemEntity->Init();
        m_systemEntity->Activate();

        m_serializeContext = m_componentApp.GetSerializeContext();
        m_serializeContext->CreateEditContext();
    }

    ~ComponentApplicationWrapper()
    {
        m_serializeContext->DestroyEditContext();
        m_systemEntity->Deactivate();

        std::vector<AZ::Component*> components =
        {
            m_systemEntity->FindComponent<AZ::AssetManagerComponent>(),
            m_systemEntity->FindComponent<AZ::JobManagerComponent>(),
            m_systemEntity->FindComponent<AZ::TaskGraphSystemComponent>(),
            m_systemEntity->FindComponent<AZ::StreamerComponent>(),
            m_systemEntity->FindComponent<AZ::UserSettingsComponent>(),
            m_systemEntity->FindComponent<AzFramework::CustomAssetTypeComponent>(),
            m_systemEntity->FindComponent<AzToolsFramework::Components::PropertyManagerComponent>()
        };

        for (auto component : components)
        {
            m_systemEntity->RemoveComponent(component);
            delete component;
        }

        m_componentApp.UnregisterComponentDescriptor(AZ::AssetManagerComponent::CreateDescriptor());
        m_componentApp.UnregisterComponentDescriptor(AZ::JobManagerComponent::CreateDescriptor());
        m_componentApp.UnregisterComponentDescriptor(AZ::StreamerComponent::CreateDescriptor());
        m_componentApp.UnregisterComponentDescriptor(AZ::TaskGraphSystemComponent::CreateDescriptor());
        m_componentApp.UnregisterComponentDescriptor(AZ::UserSettingsComponent::CreateDescriptor());
        m_componentApp.UnregisterComponentDescriptor(AzFramework::CustomAssetTypeComponent::CreateDescriptor());
        m_componentApp.UnregisterComponentDescriptor(AzToolsFramework::Components::PropertyManagerComponent::CreateDescriptor());

        m_componentApp.Destroy();
    }

private:
    // ComponentApplication must not be a pointer - it cannot be dynamically allocated
    AZ::ComponentApplication m_componentApp;
    AZ::Entity* m_systemEntity = nullptr;
    AZ::SerializeContext* m_serializeContext = nullptr;
};

int main(int argc, char **argv)
{
    const AZ::Debug::Trace tracer;
    std::optional<ComponentApplicationWrapper> componentApplicationWrapper;

    QApplication::setOrganizationName("O3DE");
    QApplication::setOrganizationDomain("o3de.org");
    QApplication::setApplicationName("O3DEWidgetGallery");

    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);

    qInstallMessageHandler(LogToDebug);

    AzQtComponents::Utilities::HandleDpiAwareness(AzQtComponents::Utilities::PerScreenDpiAware);
    std::optional<QTemporaryDir> captureSettings;
    QApplication app(argc, argv);

    QCommandLineParser parser;
    const auto helpOption = parser.addHelpOption();

    const QCommandLineOption screenshotDirOption(
        QStringLiteral("screenshot-dir"),
        QStringLiteral("Export gallery pages as png images and exit."),
        QStringLiteral("directory"));

    const QCommandLineOption pageOption(
        QStringLiteral("page"),
        QStringLiteral("Open a gallery page by name or zero-based index."),
        QStringLiteral("name-or-index"));

    parser.addOptions({
        screenshotDirOption,
        pageOption,
    });

    if (!parser.parse(app.arguments()))
    {
        std::cerr << parser.errorText().toStdString() << '\n';
        return EXIT_FAILURE;
    }
    if (!parser.positionalArguments().isEmpty())
    {
        std::cerr << "Unexpected argument: " << parser.positionalArguments().first().toStdString() << '\n';
        return EXIT_FAILURE;
    }
    if (parser.isSet(QStringLiteral("help-all")))
    {
        qputenv("QT_COMMAND_LINE_PARSER_NO_GUI_MESSAGE_BOXES", "1");
        parser.process(app);
    }
    if (parser.isSet(helpOption))
    {
        std::cout << parser.helpText().toStdString();
        return EXIT_SUCCESS;
    }

    const bool exportScreenshots = parser.isSet(screenshotDirOption);
    const QString screenshotDir = parser.value(screenshotDirOption);
    if (exportScreenshots && (screenshotDir.isEmpty() || screenshotDir.startsWith(QLatin1Char('-'))))
    {
        std::cerr << "--screenshot-dir requires a directory path. Prefix paths starting with '-' with './'.\n";
        return EXIT_FAILURE;
    }
    const QString page = parser.value(pageOption);
    if (parser.isSet(pageOption) && (page.isEmpty() || page.startsWith(QStringLiteral("--"))))
    {
        std::cerr << "--page requires a page name or index.\n";
        return EXIT_FAILURE;
    }

    componentApplicationWrapper.emplace();
    CaptureInputFilter captureInputFilter;
    if (exportScreenshots)
    {
        captureSettings.emplace();
        if (!captureSettings->isValid())
        {
            std::cerr << "Could not create temporary screenshot settings: " << captureSettings->errorString().toStdString() << '\n';
            return EXIT_FAILURE;
        }
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, captureSettings->path());
        QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, captureSettings->path());
        app.installEventFilter(&captureInputFilter);
    }

    AzQtComponents::StyleManager styleManager(&app);
    AZ::IO::FixedMaxPath engineRootPath;
    if (auto settingsRegistry = AZ::SettingsRegistry::Get(); settingsRegistry != nullptr)
    {
        settingsRegistry->Get(engineRootPath.Native(), AZ::SettingsRegistryMergeUtils::FilePathKey_EngineRootFolder);
    }
    styleManager.initialize(&app, engineRootPath);

    auto wrapper = new AzQtComponents::WindowDecorationWrapper(AzQtComponents::WindowDecorationWrapper::OptionNone);
    auto widget = new ComponentDemoWidget(wrapper);
    wrapper->setGuest(widget);
    if (exportScreenshots)
    {
        widget->setFixedSize(800, 900);
        widget->show();
    }
    else
    {
        widget->resize(550, 900);
        widget->show();
        wrapper->enableSaveRestoreGeometry("windowGeometry");
        wrapper->restoreGeometryFromSettings();
    }

    QObject::connect(widget, &ComponentDemoWidget::refreshStyle, &styleManager, [&styleManager]() {
        styleManager.Refresh();
    });

    app.setQuitOnLastWindowClosed(true);

    if (parser.isSet(pageOption))
    {
        widget->selectPage(page);
    }

    if (!exportScreenshots)
    {
        return app.exec();
    }

    bool captured = false;
    QTimer captureTimer;
    captureTimer.setSingleShot(true);
    QObject::connect(&captureTimer, &QTimer::timeout, widget, [widget, screenshotDir, &captured]()
    {
        captured = widget->captureAllPages(screenshotDir);
        QApplication::exit();
    });
    captureTimer.start(800);
    app.exec();
    if (!captured)
    {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
