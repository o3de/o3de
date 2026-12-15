/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include "AssetEditorWidget.h"
#include "AssetEditorTab.h"

#include <API/EditorAssetSystemAPI.h>
#include <API/ToolsApplicationAPI.h>

#include <AssetEditor/AssetEditorBus.h>
#include <AssetEditor/AssetEditorHeader.h>
AZ_PUSH_DISABLE_WARNING(4251, "-Wunknown-warning-option") // 'QLayoutItem::align': class 'QFlags<Qt::AlignmentFlag>' needs to have
                                                          // dll-interface to be used by clients of class 'QLayoutItem'
#include <AzToolsFramework/AssetEditor/ui_AssetEditorToolbar.h>
AZ_POP_DISABLE_WARNING
#include <AzToolsFramework/AssetEditor/ui_AssetEditorStatusBar.h>

#include <AssetBrowser/AssetSelectionModel.h>

#include <AzCore/Asset/AssetManager.h>
#include <AzCore/Asset/AssetManagerBus.h>
#include <AzCore/Asset/AssetSerializer.h>
#include <AzCore/Asset/AssetTypeInfoBus.h>
#include <AzCore/Component/ComponentApplicationBus.h>
#include <AzCore/Console/IConsole.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/IO/FileIO.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/Serialization/EditContextConstants.inl>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Serialization/Utils.h>

#include <AzCore/std/smart_ptr/make_shared.h>
#include <AzCore/std/sort.h>

#include <AzFramework/API/ApplicationAPI.h>
#include <AzFramework/Asset/GenericAssetHandler.h>
#include <AzFramework/DocumentPropertyEditor/ReflectionAdapter.h>
#include <AzFramework/StringFunc/StringFunc.h>

#include <AzQtComponents/Components/Widgets/FileDialog.h>
#include <AzQtComponents/Utilities/QtWindowUtilities.h>

#include <AzToolsFramework/ActionManager/Action/ActionManagerInterface.h>
#include <AzToolsFramework/ActionManager/HotKey/HotKeyManagerInterface.h>
#include <AzToolsFramework/Editor/EditorSettingsAPIBus.h>
#include <AzToolsFramework/UI/UICore/WidgetHelpers.h>

#include <SourceControl/SourceControlAPI.h>

#include <UI/PropertyEditor/PropertyRowWidget.hxx>
#include <UI/PropertyEditor/ReflectedPropertyEditor.hxx>

#include <UI/DocumentPropertyEditor/DocumentPropertyEditor.h>
#include <UI/DocumentPropertyEditor/FilteredDPE.h>

#include <QAction>
#include <QApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QTimer>
#include <QMessageBox>
#include <QVBoxLayout>

namespace AzToolsFramework
{
    namespace AssetEditor
    {
        //////////////////////////////////
        // AssetEditorWidgetUserSettings
        //////////////////////////////////

        static constexpr const char* k_assetEditorSettingsPath = "/O3DE/Preferences/AssetEditor/Settings";

        // Dedicated Action Manager context for the Asset Editor so its shortcuts (e.g. Ctrl+S) win over the
        // main Editor's identical ones while focus is inside the Asset Editor. See RegisterShortcutActionContext.
        static constexpr const char* k_assetEditorActionContextId = "o3de.context.assetEditor";

        void AssetEditorWidgetUserSettings::Reflect(AZ::ReflectContext* context)
        {
            if (AZ::SerializeContext* serialize = azrtti_cast<AZ::SerializeContext*>(context))
            {
                serialize->Class<AssetEditorWidgetUserSettings>()
                    ->Version(1)
                    ->Field("m_recentFiles", &AssetEditorWidgetUserSettings::m_recentFiles)
                    ->Field("m_recentPathPerAssetType", &AssetEditorWidgetUserSettings::m_recentPathPerAssetType)
                    ;
            }
        }

        AssetEditorWidgetUserSettings::AssetEditorWidgetUserSettings()
        {
           
        }

        void AssetEditorWidgetUserSettings::AddRecentPath(AZ::Data::AssetType assetType, const AZStd::string& recentPath)
        {
            char projectPath[AZ_MAX_PATH_LEN];
            AZ::IO::FileIOBase::GetInstance()->ResolvePath("@projectroot@", projectPath, AZ_MAX_PATH_LEN);

            AZStd::string folderPath = recentPath;
            AZ::StringFunc::Path::GetFolderPath(recentPath.c_str(), folderPath);

            AZStd::string absolutePath = recentPath;
            if (AZ::StringFunc::Path::IsRelative(absolutePath.c_str()))
            {
                absolutePath = AZStd::string::format("%s/%s", projectPath, recentPath.c_str());
            }

            // Normalize the path (consistent separators, no double slashes, resolved case)
            // to ensure reliable deduplication and lookup via GetSourceInfoBySourcePath.
            AZ::StringFunc::Path::Normalize(absolutePath);

            // Only store the recent folder path if it is within the project directory.
            // Paths pointing to the Cache or other non-project locations should not be
            // used as defaults for Save As dialogs.
            if (AZ::StringFunc::StartsWith(folderPath, projectPath, false))
            {
                const auto& it = m_recentPathPerAssetType.find(assetType);
                if (it != m_recentPathPerAssetType.end())
                {
                    // Case insensitive compare, the asset path passed in may come from the asset hint which is lowercase
                    if (!AZ::StringFunc::Equal(folderPath, it->second, false))
                    {
                        m_recentPathPerAssetType.insert_or_assign(assetType, folderPath.c_str());
                    }
                }
                else
                {
                    m_recentPathPerAssetType.insert_or_assign(assetType, folderPath);
                }
            }

            auto item = AZStd::find_if(m_recentFiles.begin(), m_recentFiles.end(), [&absolutePath](const AZStd::string& path)
            {
                return AZ::StringFunc::Equal(absolutePath, path, false);
            });

            // Only add it to recent files if it's not already there
            if (item == m_recentFiles.end())
            {
                m_recentFiles.emplace(m_recentFiles.begin(), absolutePath);
            }

            while (m_recentFiles.size() > 10)
            {
                m_recentFiles.pop_back();
            }


        }

        void AssetEditorWidgetUserSettings::Clear()
        {
            m_recentFiles.clear();
            m_recentPathPerAssetType.clear();
        }

        const AZStd::string AssetEditorWidgetUserSettings::GetRecentPathForAssetType(AZ::Data::AssetType assetType) const
        {
            if (m_recentPathPerAssetType.contains(assetType))
            {
                return m_recentPathPerAssetType.find(assetType)->second;
            }
            return {};
        }

        //////////////////////////////////////////////////////////////////////////
        // AssetEditorWidget
        //////////////////////////////////////////////////////////////////////////

        

        AssetEditorWidget::AssetEditorWidget(QWidget* parent)
            : QWidget(parent)
            , m_statusBar(new Ui::AssetEditorStatusBar())
        {
            AZ::ComponentApplicationBus::BroadcastResult(m_serializeContext, &AZ::ComponentApplicationRequests::GetSerializeContext);
            AZ_Assert(m_serializeContext, "Failed to retrieve serialize context.");

            setObjectName("AssetEditorWidget");

            QVBoxLayout* mainLayout = new QVBoxLayout();
            mainLayout->setContentsMargins(0, 0, 0, 0);
            mainLayout->setSpacing(0);

            m_tabs = new AzQtComponents::TabWidget(this);
            m_tabs->setObjectName("AssetEditorTabWidget");
            AzQtComponents::TabWidget::applySecondaryStyle(m_tabs, false);
            m_tabs->setContentsMargins(0, 0, 0, 0);
            m_tabs->setTabsClosable(true);
            m_tabs->setMovable(true);
            mainLayout->addWidget(m_tabs);

            connect(m_tabs, &QTabWidget::tabCloseRequested, this, &AssetEditorWidget::onTabCloseButtonPressed);
            connect(m_tabs, &AzQtComponents::TabWidget::currentChanged, this, &AssetEditorWidget::currentTabChanged);
            
            QWidget* statusBarWidget = new QWidget(this);
            statusBarWidget->setObjectName("AssetEditorStatusBar");
            m_statusBar->setupUi(statusBarWidget);
            m_statusBar->textEdit->setText("");
            m_statusBar->textEdit->setTextInteractionFlags(Qt::TextSelectableByMouse);

            mainLayout->addWidget(statusBarWidget);

            PopulateGenericAssetTypes();

            QMenuBar* mainMenu = new QMenuBar(this);
            mainMenu->setNativeMenuBar(false);
            QMenu* fileMenu = mainMenu->addMenu(tr("&File"));
            // Add Create New Asset menu and populate it with all asset types that have GenericAssetHandler
            m_newAssetMenu = fileMenu->addMenu(tr("&New"));

            // ----------------------------------------------------------------
            // Build nested submenus from asset group strings
            // e.g. "GS/Core" -> [GS] -> [Core] -> [assets]
            // Single-entry groups are collapsed into their parent menu.
            // ----------------------------------------------------------------

            // Pass 1: Collect asset entries with their resolved group paths
            struct NewMenuEntry
            {
                AZ::Data::AssetType assetType;
                QString displayName;
                QStringList groupSegments;
            };
            QVector<NewMenuEntry> menuEntries;

            for (const auto& assetType : m_genericAssetTypes)
            {
                QString assetTypeName;
                AZ::AssetTypeInfoBus::EventResult(assetTypeName, assetType, &AZ::AssetTypeInfo::GetAssetTypeDisplayName);
                if (assetTypeName.isEmpty())
                {
                    continue;
                }

                const char* groupRaw = nullptr;
                AZ::AssetTypeInfoBus::EventResult(groupRaw, assetType, &AZ::AssetTypeInfo::GetGroup);
                QString group = groupRaw ? QString(groupRaw).trimmed() : QString();

                NewMenuEntry entry;
                entry.assetType = assetType;
                entry.displayName = assetTypeName;
                entry.groupSegments = group.isEmpty()
                    ? QStringList()
                    : group.split('/', Qt::SkipEmptyParts);
                menuEntries.push_back(entry);
            }

            // Pass 2: Count how many entries share each group prefix.
            // A prefix path maps to the total number of entries underneath it.
            QMap<QString, int> prefixCounts;
            for (const auto& entry : menuEntries)
            {
                QString path;
                for (const QString& seg : entry.groupSegments)
                {
                    if (!path.isEmpty())
                    {
                        path += '/';
                    }
                    path += seg;
                    prefixCounts[path]++;
                }
            }

            // Pass 3: Build menus, skipping group levels that contain only 1 entry
            QMap<QString, QMenu*> groupMenuCache;

            for (const auto& entry : menuEntries)
            {
                QMenu* targetMenu = m_newAssetMenu;

                QString path;
                for (const QString& segment : entry.groupSegments)
                {
                    if (!path.isEmpty())
                    {
                        path += '/';
                    }
                    path += segment;

                    // Only create a submenu if this group level has more than 1 entry
                    if (prefixCounts.value(path) <= 1)
                    {
                        continue;
                    }

                    if (!groupMenuCache.contains(path))
                    {
                        groupMenuCache[path] = targetMenu->addMenu(segment);
                    }
                    targetMenu = groupMenuCache[path];
                }

                QAction* newAssetAction = targetMenu->addAction(entry.displayName);
                connect(
                    newAssetAction,
                    &QAction::triggered,
                    this,
                    [assetType = entry.assetType, this]()
                    {
                        CreateAsset(assetType, AZ::Uuid::CreateNull());
                    }
                );
            }

            QAction* openAssetAction = fileMenu->addAction(tr("&Open..."));
            connect(openAssetAction, &QAction::triggered, this, &AssetEditorWidget::OpenAssetWithDialog);

            m_recentFileMenu = fileMenu->addMenu(tr("Open Recent"));

            fileMenu->addSeparator();

            m_saveAssetAction = fileMenu->addAction(tr("&Save"));
            m_saveAssetAction->setShortcut(QKeySequence::Save);
            m_saveAssetAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
            connect(m_saveAssetAction, &QAction::triggered, this, &AssetEditorWidget::SaveAsset);

            m_saveAsAssetAction = fileMenu->addAction(tr("&Save As"));
            m_saveAsAssetAction->setShortcut(QKeySequence::SaveAs);
            m_saveAsAssetAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
            connect(m_saveAsAssetAction, &QAction::triggered, this, &AssetEditorWidget::SaveAssetAs);

            m_saveAllAssetsAction = fileMenu->addAction(tr("Save All"));
            connect(m_saveAllAssetsAction, &QAction::triggered, this, &AssetEditorWidget::SaveAll);

            // The Save actions are disabled by default.
            // They are activated when an asset is created/opened.
            m_saveAssetAction->setEnabled(false);
            m_saveAsAssetAction->setEnabled(false);
            m_saveAllAssetsAction->setEnabled(false);

            QMenu* editMenu = mainMenu->addMenu(tr("&Edit"));

            m_undoAction = editMenu->addAction(tr("&Undo"));
            m_undoAction->setShortcut(QKeySequence::Undo);
            connect(m_undoAction, &QAction::triggered, this, &AssetEditorWidget::Undo);

            m_redoAction = editMenu->addAction(tr("&Redo"));
            m_redoAction->setShortcut(QKeySequence::Redo);
            connect(m_redoAction, &QAction::triggered, this, &AssetEditorWidget::Redo);

            // Like the save actions, the undo/redo shortcuts are scoped to this widget for their menu labels;
            // the actual key handling is claimed in event() so it cannot be lost to the main Editor's identical
            // Undo/Redo (which would otherwise undo the level while the Asset Editor has focus).
            m_undoAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);
            m_redoAction->setShortcutContext(Qt::WidgetWithChildrenShortcut);

            m_undoAction->setEnabled(false);
            m_redoAction->setEnabled(false);

            QMenu* viewMenu = mainMenu->addMenu(tr("&View"));

            QAction* expandAll = viewMenu->addAction(tr("&Expand All"));
            connect(expandAll, &QAction::triggered, this, &AssetEditorWidget::ExpandAll);

            QAction* collapseAll = viewMenu->addAction(tr("&Collapse All"));
            connect(collapseAll, &QAction::triggered, this, &AssetEditorWidget::CollapseAll);

            mainLayout->setMenuBar(mainMenu);

            setLayout(mainLayout);

            RegisterShortcutActionContext();

            QObject::connect(m_recentFileMenu, &QMenu::aboutToShow, this, &AssetEditorWidget::PopulateRecentMenu);

            // Load settings
            if (auto settingsRegistry = AZ::SettingsRegistry::Get())
            {
                if (settingsRegistry->GetObject(m_userSettings, k_assetEditorSettingsPath))
                {
                    UpdateRecentFileListState();
                }
            }

        }


        AssetEditorWidget::~AssetEditorWidget()
        {
            SaveSettings();
        }

        void AssetEditorWidget::SaveSettings()
        {
            // Save all of the graph view configuration settings to the settings registry.
            if (auto settingsRegistry = AZ::SettingsRegistry::Get())
            {
                if (!settingsRegistry->SetObject(k_assetEditorSettingsPath, m_userSettings))
                {
                    AZ_Printf("AssetEditorWidget", "Failed to set registry object");
                }

                AzToolsFramework::EditorSettingsAPIBus::Broadcast(&AzToolsFramework::EditorSettingsAPIBus::Events::SaveSettingsRegistryFile);
            }
        }

        void AssetEditorWidget::SaveAll()
        {
            CommitInProgressEdit();

            for (int tabIndex = 0; tabIndex < m_tabs->count(); tabIndex++)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                if (!tab->IsDirty())
                {
                    continue;
                }

                tab->SaveAsset();
            }
        }

        bool AssetEditorWidget::SaveAllAndClose()
        {
            AssetEditorTab::SaveCompleteCallback saveCompleteCallback = [this]() -> void
            {
                // Check that all tabs are clean.
                for (int tabIndex = 0; tabIndex < m_tabs->count(); tabIndex++)
                {
                    AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                    if (tab->IsDirty() && !tab->UserRefusedSave())
                    {
                        return;
                    }
                }

                CloseOnNextTick();
            };

            // Ensure the UserRefusedSave flag is reset so that if this gets called twice, dirty tabs aren't ignored.
            for (int tabIndex = m_tabs->count() - 1; tabIndex >= 0; tabIndex--)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                tab->ClearUserRefusedSaveFlag();
            }

            if (!m_tabs->count())
            {
                parentWidget()->parentWidget()->close();
                return true;
            }

            for (int tabIndex = m_tabs->count() - 1; tabIndex >= 0; tabIndex--)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                if (!tab)
                {
                    continue;
                }

                if (!tab->IsDirty())
                {
                    continue;
                }

                if (!tab->TrySaveAsset(saveCompleteCallback))
                {
                    // Action has been canceled.
                    return false;
                }
            }

            return true;
        }

        void AssetEditorWidget::CreateAsset(AZ::Data::AssetType assetType, const AZ::Uuid& observerToken)
        {
            QString newAssetName = QString(tr("New Asset %1").arg(m_nextNewAssetIndex++));
            AssetEditorTab* newTab = MakeNewTab(newAssetName);
            newTab->CreateAsset(assetType, newAssetName, observerToken);
        }

        void AssetEditorWidget::OpenAsset(const AZ::Data::Asset<AZ::Data::AssetData> asset)
        {
            AZ::Data::AssetInfo typeInfo;
            AZ::Data::AssetCatalogRequestBus::BroadcastResult(
                typeInfo, &AZ::Data::AssetCatalogRequestBus::Events::GetAssetInfoById, asset.GetId());

            // Check if there is an asset to open
            if (typeInfo.m_relativePath.empty())
            {
                return;
            }

            // Resolve the source path via the source UUID so that the stored path
            // round-trips through GetSourceInfoBySourcePath (used by Open Recent).
            AZ::Data::AssetInfo sourceInfo;
            AZStd::string watchFolder;
            bool sourceFound = false;
            AzToolsFramework::AssetSystemRequestBus::BroadcastResult(
                sourceFound,
                &AzToolsFramework::AssetSystem::AssetSystemRequest::GetSourceInfoBySourceUUID,
                asset.GetId().m_guid,
                sourceInfo,
                watchFolder);

            AZStd::string fullPath;
            if (sourceFound)
            {
                AzFramework::StringFunc::Path::Join(watchFolder.c_str(), sourceInfo.m_relativePath.c_str(), fullPath);
            }

            AZStd::string fileName = typeInfo.m_relativePath;

            if (AzFramework::StringFunc::Path::Normalize(fileName))
            {
                AzFramework::StringFunc::Path::StripPath(fileName);
            }

            if (!fullPath.empty())
            {
                AddRecentPath(asset.GetType(), fullPath.c_str());
            }

            AssetEditorTab* tab = FindTabForAsset(asset.GetId());
            if (tab)
            {
                // This asset is already open, just switch to the correct tab.
                m_tabs->setCurrentWidget(tab);
            }
            else
            {
                AssetEditorTab* newTab = MakeNewTab(fileName.c_str());
                newTab->LoadAsset(asset.GetId(), asset.GetType(), fileName.c_str());
            }
        }

        void AssetEditorWidget::OpenAssetWithDialog()
        {
            AssetSelectionModel selection = AssetSelectionModel::AssetTypeSelection(m_genericAssetTypes);
            EditorRequests::Bus::Broadcast(&EditorRequests::BrowseForAssets, selection);
            if (selection.IsValid())
            {
                auto product = azrtti_cast<const ProductAssetBrowserEntry*>(selection.GetResult());

                AssetEditorTab* tab = FindTabForAsset(product->GetAssetId());
                if (tab)
                {
                    // This asset is already open, just switch to the correct tab.
                    m_tabs->setCurrentWidget(tab);
                }
                else
                {
                    AssetEditorTab* newTab = MakeNewTab(product->GetName().c_str());
                    newTab->LoadAsset(product->GetAssetId(), product->GetAssetType(), product->GetName().c_str());
                }

                AddRecentPath(product->GetAssetType(), product->GetFullPath());
            }
        }

        void AssetEditorWidget::OpenAssetFromPath(const AZStd::string& assetPath)
        {
            // ----------------------------------------------------------------
            // Step 1: Resolve the path to an asset ID and type.
            //         Try as a source path first. If that fails, treat it as
            //         a product/cache path (legacy recent entries stored cache
            //         paths before the fix).
            // ----------------------------------------------------------------
            AZ::Data::AssetId assetId;
            AZ::Data::AssetType assetType;

            // Try source path resolution.
            bool hasResult = false;
            AZ::Data::AssetInfo sourceInfo;
            AZStd::string watchFolder;
            AzToolsFramework::AssetSystemRequestBus::BroadcastResult(
                hasResult,
                &AzToolsFramework::AssetSystem::AssetSystemRequest::GetSourceInfoBySourcePath,
                assetPath.c_str(),
                sourceInfo,
                watchFolder);

            if (hasResult)
            {
                AZ::Data::AssetInfo productInfo;
                AZ::Data::AssetCatalogRequestBus::BroadcastResult(
                    productInfo, &AZ::Data::AssetCatalogRequestBus::Events::GetAssetInfoById, sourceInfo.m_assetId);

                if (!productInfo.m_assetType.IsNull())
                {
                    assetId = sourceInfo.m_assetId;
                    assetType = productInfo.m_assetType;
                }
            }

            // Fallback: treat the path as a product/cache path.
            if (assetId.IsValid() == false)
            {
                AZStd::string relativePath;
                bool productResult = false;
                AzToolsFramework::AssetSystemRequestBus::BroadcastResult(
                    productResult,
                    &AzToolsFramework::AssetSystem::AssetSystemRequest::GetRelativeProductPathFromFullSourceOrProductPath,
                    assetPath,
                    relativePath);

                if (productResult && !relativePath.empty())
                {
                    AZ::Data::AssetCatalogRequestBus::BroadcastResult(
                        assetId,
                        &AZ::Data::AssetCatalogRequestBus::Events::GetAssetIdByPath,
                        relativePath.c_str(),
                        AZ::Data::s_invalidAssetType,
                        false);

                    if (assetId.IsValid())
                    {
                        AZ::Data::AssetInfo catalogInfo;
                        AZ::Data::AssetCatalogRequestBus::BroadcastResult(
                            catalogInfo, &AZ::Data::AssetCatalogRequestBus::Events::GetAssetInfoById, assetId);
                        assetType = catalogInfo.m_assetType;
                    }
                }
            }

            if (!assetId.IsValid() || assetType.IsNull())
            {
                AZ_Warning("AssetEditor", false, "Open Recent: could not resolve asset for path '%s'.", assetPath.c_str());
                return;
            }

            if (!IsValidAssetType(assetType))
            {
                AZ_Warning("AssetEditor", false, "Open Recent: asset type %s is not editable (path: %s).",
                    assetType.ToFixedString().c_str(), assetPath.c_str());
                return;
            }

            // ----------------------------------------------------------------
            // Step 2: Open the asset.
            // ----------------------------------------------------------------
            AZStd::string fileName = assetPath;
            if (AzFramework::StringFunc::Path::Normalize(fileName))
            {
                AzFramework::StringFunc::Path::StripPath(fileName);
            }

            AssetEditorTab* tab = FindTabForAsset(assetId);
            if (tab)
            {
                m_tabs->setCurrentWidget(tab);
            }
            else
            {
                AssetEditorTab* newTab = MakeNewTab(fileName.c_str());
                newTab->LoadAsset(assetId, assetType, fileName.c_str());
            }
        }

        bool AssetEditorWidget::SaveAssetToPath(AZStd::string_view assetPath)
        {
            AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget());
            tab->SaveAsset();

            return tab->SaveAssetToPath(assetPath.data());
        }

        void AssetEditorWidget::RegisterShortcutActionContext()
        {
            // The Asset Editor pane shares its top-level window with the main Editor, whose Ctrl+S (save level)
            // and Ctrl+Z/Ctrl+Y (undo/redo) are dispatched by the Action Manager: a per-context event filter
            // installed on the context's widget claims the shortcut on QEvent::ShortcutOverride and consumes it
            // before it reaches parent widgets. Giving the Asset Editor its own action context installs that
            // filter on this widget - a descendant of the main window - so it runs first and triggers the Asset
            // Editor's own actions (registered on this widget via addAction below) instead of the main Editor's.
            // This is the standard O3DE way to let duplicated shortcut hotkeys coexist, and keeps the shortcuts
            // rebindable through the Hotkey Manager (no hard-coded key handling).
            auto* actionManager = AZ::Interface<ActionManagerInterface>::Get();
            auto* hotKeyManager = AZ::Interface<HotKeyManagerInterface>::Get();
            if (!actionManager || !hotKeyManager)
            {
                return;
            }

            if (!actionManager->IsActionContextRegistered(k_assetEditorActionContextId))
            {
                ActionContextProperties contextProperties;
                contextProperties.m_name = "O3DE Asset Editor";
                actionManager->RegisterActionContext(k_assetEditorActionContextId, contextProperties);
            }

            // The context's widget watcher triggers matching actions found on the watched widget, so these
            // actions must be added to this widget (not just the menus) to be reachable.
            addAction(m_saveAssetAction);
            addAction(m_saveAsAssetAction);
            addAction(m_undoAction);
            addAction(m_redoAction);

            hotKeyManager->AssignWidgetToActionContext(k_assetEditorActionContextId, this);
        }

        void AssetEditorWidget::CommitInProgressEdit()
        {
            // Clearing focus fires the editor's focus-out, which writes the value (and its undo entry) into the
            // model so the save below captures the committed data.
            AzQtComponents::ClearFocusWithin(this);
        }

        void AssetEditorWidget::SaveAsset()
        {
            if (!m_tabs->count())
            {
                return;
            }

            CommitInProgressEdit();

            AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget());
            tab->SaveAsset();

        }

        void AssetEditorWidget::SaveAssetAs()
        {
            if (!m_tabs->count())
            {
                return;
            }

            CommitInProgressEdit();

            AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget());
            tab->SaveAsDialog();
        }

        void AssetEditorWidget::Undo()
        {
            if (AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget()))
            {
                tab->Undo();
            }
        }

        void AssetEditorWidget::Redo()
        {
            if (AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget()))
            {
                tab->Redo();
            }
        }

        void AssetEditorWidget::UpdateUndoRedoActionsStatus()
        {
            // Keep Undo/Redo enabled whenever a tab is open - even with empty history - so the action-context
            // watcher always claims Ctrl+Z / Ctrl+Y while an asset is open and they never fall through to the
            // main Editor's level undo. The tab's Undo()/Redo() are no-ops when there is nothing to undo/redo.
            // (When no tab is open the actions are disabled, releasing the shortcut back to the level.)
            AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget());
            if (m_undoAction)
            {
                m_undoAction->setEnabled(tab != nullptr);
            }
            if (m_redoAction)
            {
                m_redoAction->setEnabled(tab != nullptr);
            }
        }

        void AssetEditorWidget::currentTabChanged(int /*newCurrentIndex*/)
        {
            UpdateSaveMenuActionsStatus();
            UpdateUndoRedoActionsStatus();
        }

        void AssetEditorWidget::onTabCloseButtonPressed(int tabIndexToClose)
        {
            AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndexToClose));
            if (!tab)
            {
                return;
            }

            tab->ClearUserRefusedSaveFlag();

            AssetEditorTab::SaveCompleteCallback saveCompleteCallback = [this, tabIndexToClose, tab]() -> void
            {
                if (!tab->IsDirty() || tab->UserRefusedSave())
                {
                    m_tabs->removeTab(tabIndexToClose);
                }
            };


            if (tab->IsDirty())
            {
                tab->TrySaveAsset(saveCompleteCallback);
                return;
            }

            m_tabs->removeTab(tabIndexToClose);
            delete tab;
        }

        void AssetEditorWidget::CloseTab(AssetEditorTab* tab)
        {
            int index = m_tabs->indexOf(tab);
            if (index >= 0)
            {
                m_tabs->removeTab(index);
                delete tab;
            }
        }

        void AssetEditorWidget::CloseOnNextTick()
        {
            // Close the window on the next tick so that the parent widgets finish processing any current event correctly.
            QTimer::singleShot(0, this, [this]()
            {
                    // Close tabs
                for (int tabIndex = m_tabs->count() - 1; tabIndex >= 0; tabIndex--)
                {
                    AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                    m_tabs->removeTab(tabIndex);
                    tab->deleteLater();
                }

                parentWidget()->parentWidget()->close();
            });
        }

        void AssetEditorWidget::CloseTabAndContainerIfEmpty(AssetEditorTab* tab)
        {
            CloseTab(tab);
            if (!m_tabs->count())
            {
                CloseOnNextTick();
            }
        }

        bool AssetEditorWidget::IsValidAssetType(const AZ::Data::AssetType& assetType) const
        {
            auto typeIter = AZStd::find_if(
                m_genericAssetTypes.begin(),
                m_genericAssetTypes.end(),
                [assetType](const AZ::Data::AssetType& testType)
                {
                    return assetType == testType;
                });

            if (typeIter != m_genericAssetTypes.end())
            {
                return true;
            }
            return false;
        }

        AssetEditorTab* AssetEditorWidget::MakeNewTab(const QString& name)
        {
            AssetEditorTab* newTab = new AssetEditorTab(m_tabs);
            m_tabs->addTab(newTab, name);

            connect(newTab, &AssetEditorTab::OnAssetSaveFailedSignal, this, &AssetEditorWidget::OnAssetSaveFailed);
            connect(newTab, &AssetEditorTab::OnAssetOpenedSignal, this, &AssetEditorWidget::OnAssetOpened);

            return newTab;
        }

        AssetEditorTab* AssetEditorWidget::FindTabForAsset(const AZ::Data::AssetId& assetId) const
        {
            for (int tabIndex = 0; tabIndex < m_tabs->count(); tabIndex++)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                if (assetId == tab->GetAssetId())
                    return tab;
            }

            return nullptr;
        }

        void AssetEditorWidget::PopulateGenericAssetTypes()
        {
            auto enumerateCallback = [this](const AZ::SerializeContext::ClassData* classData, const AZ::Uuid& /*typeId*/) -> bool
            {
                AZ::Data::AssetType assetType = classData->m_typeId;

                // make sure this is not base class
                if (assetType == AZ::AzTypeInfo<AZ::Data::AssetData>::Uuid() ||
                    AZ::FindAttribute(AZ::Edit::Attributes::EnableForAssetEditor, classData->m_attributes) == nullptr)
                {
                    return true;
                }

                // narrow down all reflected AssetTypeInfos to those that have a GenericAssetHandler
                AZ::Data::AssetManager& manager = AZ::Data::AssetManager::Instance();
                if (const AZ::Data::AssetHandler* assetHandler = manager.GetHandler(classData->m_typeId))
                {
                    if (!azrtti_istypeof<AzFramework::GenericAssetHandlerBase>(assetHandler))
                    {
                        // its not the generic asset handler.
                        return true;
                    }
                }

                m_genericAssetTypes.push_back(assetType);
                return true;
            };

            m_serializeContext->EnumerateDerived(enumerateCallback, AZ::Uuid::CreateNull(), AZ::AzTypeInfo<AZ::Data::AssetData>::Uuid());

            AZStd::sort(
                m_genericAssetTypes.begin(),
                m_genericAssetTypes.end(),
                [&](const AZ::Data::AssetType& lhsAssetType, const AZ::Data::AssetType& rhsAssetType)
                {
                    AZStd::string lhsAssetTypeName = "";
                    AZ::AssetTypeInfoBus::EventResult(lhsAssetTypeName, lhsAssetType, &AZ::AssetTypeInfo::GetAssetTypeDisplayName);
                    AZStd::string rhsAssetTypeName = "";
                    AZ::AssetTypeInfoBus::EventResult(rhsAssetTypeName, rhsAssetType, &AZ::AssetTypeInfo::GetAssetTypeDisplayName);
                    return lhsAssetTypeName < rhsAssetTypeName;
                });
        }

        void AssetEditorWidget::ExpandAll()
        {
            for (int tabIndex = 0; tabIndex < m_tabs->count(); tabIndex++)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                tab->ExpandAll();
            }
        }

        void AssetEditorWidget::CollapseAll()
        {
            for (int tabIndex = 0; tabIndex < m_tabs->count(); tabIndex++)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                tab->CollapseAll();
            }
        }

       void AssetEditorWidget::SetCurrentTab(AssetEditorTab* tab)
        {
            m_tabs->setCurrentWidget(tab);
        }

        void AssetEditorWidget::UpdateTabTitle(AssetEditorTab* tab)
        {
            // Ensure the name is up to date and add a "*" if the asset is dirty.
            QString assetName = tab->GetAssetName();
            if (tab->IsDirty())
            {
                assetName.append("*");
            }

            int index = m_tabs->indexOf(tab);
            m_tabs->setTabText(index, assetName);
        }

        const QString AssetEditorWidget::GetRecentPathForAssetType(AZ::Data::AssetType assetType) const
        {
            auto& it = m_userSettings.GetRecentPathForAssetType(assetType);

            return QString(it.c_str());
        }

        void AssetEditorWidget::SetStatusText(const QString& assetStatus)
        {
            m_statusBar->textEdit->setText(assetStatus);
        }

        void AssetEditorWidget::AddRecentPath(AZ::Data::AssetType assetType, const AZStd::string& recentPath)
        {
            m_userSettings.AddRecentPath(assetType, recentPath);
            UpdateRecentFileListState();
            SaveSettings();
        }

        void AssetEditorWidget::PopulateRecentMenu()
        {
            m_recentFileMenu->clear();

            if (m_userSettings.GetRecentFiles().empty())
            {
                m_recentFileMenu->setEnabled(false);
            }
            else
            {
                m_recentFileMenu->setEnabled(true);

                for (const AZStd::string& recentFile : m_userSettings.GetRecentFiles())
                {
                    // Try to get a short display name from the product path.
                    bool hasResult = false;
                    AZStd::string relativePath;
                    AzToolsFramework::AssetSystemRequestBus::BroadcastResult(
                        hasResult,
                        &AzToolsFramework::AssetSystem::AssetSystemRequest::GetRelativeProductPathFromFullSourceOrProductPath,
                        recentFile,
                        relativePath);

                    if (!hasResult)
                    {
                        // Fall back to the filename portion of the stored path.
                        relativePath = recentFile;
                        AzFramework::StringFunc::Path::StripPath(relativePath);
                        if (relativePath.empty())
                        {
                            continue;
                        }
                    }

                    QAction* action = m_recentFileMenu->addAction(relativePath.c_str());
                    connect(
                        action,
                        &QAction::triggered,
                        this,
                        [recentFile, this]()
                        {
                            this->OpenAssetFromPath(recentFile);
                        });
                }
            }
        }

        void AssetEditorWidget::UpdateSaveMenuActionsStatus()
        {
            if (!m_tabs->count())
            {
                m_saveAllAssetsAction->setEnabled(false);
                m_saveAssetAction->setEnabled(false);
                m_saveAsAssetAction->setEnabled(false);
                return;
            }

            // Enable the save all option if any tabs are dirty.
            bool haveDirtyTabs = false;

            for (int tabIndex = 0; tabIndex < m_tabs->count(); tabIndex++)
            {
                AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->widget(tabIndex));
                if (tab->IsDirty())
                {
                    haveDirtyTabs = true;
                    break;
                }
            }

            m_saveAllAssetsAction->setEnabled(haveDirtyTabs);

            // Current tab
            AssetEditorTab* tab = qobject_cast<AssetEditorTab*>(m_tabs->currentWidget());
            if (tab)
            {
                // Enable the Save option depending on whether the current tab is dirty.
                m_saveAssetAction->setEnabled(tab->IsDirty());

                // Always enable Save As... if a tab is active.
                m_saveAsAssetAction->setEnabled(true);
            }
        }

        void AssetEditorWidget::OnAssetSaveFailed(const AZStd::string& error)
        {
            Q_EMIT OnAssetSaveFailedSignal(error);
        }

        void AssetEditorWidget::OnAssetOpened(const AZ::Data::Asset<AZ::Data::AssetData>& asset)
        {
            Q_EMIT OnAssetOpenedSignal(asset);
        }

        void AssetEditorWidget::UpdateRecentFileListState()
        {
            if (m_recentFileMenu)
            {
                if (m_userSettings.GetRecentFiles().empty())
                {
                    m_recentFileMenu->setEnabled(false);
                }
                else
                {
                    m_recentFileMenu->setEnabled(true);
                }
            }
        }
        
        void AssetEditorWidget::ShowAddAssetMenu(const QToolButton* menuButton)
        {
            const auto position = menuButton->mapToGlobal(menuButton->geometry().bottomLeft());
            m_newAssetMenu->exec(position);
        }

    } // namespace AssetEditor
} // namespace AzToolsFramework

