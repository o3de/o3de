/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <ScriptCanvas/Core/Connection.h>
#include <ScriptCanvas/Core/Graph.h>
#include <ScriptCanvas/Core/Node.h>
#include <ScriptCanvasDeveloper/ScriptCanvasDeveloperComponent.h>

#if defined(IMGUI_ENABLED)
#include <imgui/imgui.h>
#endif

namespace ScriptCanvasDeveloperComponentCpp
{
    const char* GetListEntryFromAZStdStringVector(void* data, int index)
    {
        const auto& entries = *static_cast<const AZStd::vector<AZStd::string>*>(data);
        if (index < 0 || static_cast<size_t>(index) >= entries.size())
        {
            return nullptr;
        }
        return entries[index].c_str();
    }
}

namespace ScriptCanvas::Developer
{
    void SystemComponent::Reflect(AZ::ReflectContext* context)
    {
        if (auto serialize = azrtti_cast<AZ::SerializeContext*>(context))
        {
            serialize->Class<SystemComponent, AZ::Component>()
                ->Version(0)
                ;
        }

        ScriptCanvas::Execution::PerformanceStatistician::Reflect(context);
    }

    void SystemComponent::GetProvidedServices(AZ::ComponentDescriptor::DependencyArrayType& provided)
    {
        provided.push_back(AZ_CRC_CE("ScriptCanvasDeveloperService"));
    }


    void SystemComponent::Init()
    {
    }

    void SystemComponent::Activate()
    {
#ifdef IMGUI_ENABLED
        ImGui::ImGuiUpdateListenerBus::Handler::BusConnect();
#endif // IMGUI_ENABLED
    }

    void SystemComponent::Deactivate()
    {
#ifdef IMGUI_ENABLED
        ImGui::ImGuiUpdateListenerBus::Handler::BusDisconnect();
#endif 
    }

#ifdef IMGUI_ENABLED
    void SystemComponent::FullPerformanceWindow()
    {
        GraphHistoryListBox();
    }

    void SystemComponent::GraphHistoryListBox()
    {
        AZStd::vector<AZStd::string> scriptHistory = m_perfStatistician.GetExecutedScriptsSinceLastSnapshot();
        int index = 0;
        const int k_HeightInItemCount = 30;
        ImGui::ListBox(":Graph", &index, &ScriptCanvasDeveloperComponentCpp::GetListEntryFromAZStdStringVector, &scriptHistory, aznumeric_cast<int>(scriptHistory.size()), k_HeightInItemCount);
    }
#endif // IMGUI_ENABLED

    void SystemComponent::OnImGuiMainMenuUpdate()
    {
#ifdef IMGUI_ENABLED

        if (ImGui::BeginMenu("Script Canvas"))
        {
            FullPerformanceWindow();
            ImGui::EndMenu();
        }
#endif
    }
}
