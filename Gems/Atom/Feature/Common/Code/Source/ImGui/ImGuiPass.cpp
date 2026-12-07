/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <ImGui/ImGuiPass.h>
#include <ImGuiBackend.h>

#include <AzFramework/Input/Devices/Gamepad/InputDeviceGamepad.h>
#include <AzFramework/Input/Devices/Keyboard/InputDeviceKeyboard.h>
#include <AzFramework/Input/Devices/Mouse/InputDeviceMouse.h>
#include <AzFramework/Input/Devices/Touch/InputDeviceTouch.h>

#include <AzCore/Instance/InstanceDatabase.h>

#include <Atom/RHI/CommandList.h>

#include <Atom/RHI.Reflect/InputStreamLayoutBuilder.h>

#include <Atom/RPI.Public/DynamicDraw/DynamicDrawInterface.h>
#include <Atom/RPI.Public/Image/ImageSystemInterface.h>
#include <Atom/RPI.Public/Image/StreamingImagePool.h>
#include <Atom/RPI.Public/Pass/PassUtils.h>
#include <Atom/RPI.Public/RenderPipeline.h>
#include <Atom/RPI.Public/RPISystemInterface.h>
#include <Atom/RPI.Public/RPIUtils.h>
#include <Atom/RPI.Public/Scene.h>

#include <Atom_Feature_Traits_Platform.h>
#include <Atom/Feature/ImGui/SystemBus.h>

namespace AZ
{
    namespace Render
    {
        namespace
        {
            [[maybe_unused]] static const char* PassName = "ImGuiPass";
            static const char* ImguiShaderFilePath = "Shaders/imgui/imgui.azshader";
#if defined(IMGUI_DISABLED)
            constexpr bool ImGuiPassAvailable = false;
#else
            constexpr bool ImGuiPassAvailable = true;
#endif
        }

        class ImguiContextScope
        {
        public:
            explicit ImguiContextScope(ImGuiContext* newContext = nullptr)
                : m_savedContext(ImGui::GetCurrentContext())
            {
                ImGui::SetCurrentContext(newContext);
            }

            ~ImguiContextScope()
            {
                ImGui::SetCurrentContext(m_savedContext);
            }

        private:
            ImGuiContext* m_savedContext = nullptr;
        };

        RPI::Ptr<Render::ImGuiPass> ImGuiPass::Create(const RPI::PassDescriptor& descriptor)
        {
            return aznew ImGuiPass(descriptor);
        }

        ImGuiPass::ImGuiPass(const RPI::PassDescriptor& descriptor)
            : Base(descriptor)
            , AzFramework::InputChannelEventListener(AzFramework::InputChannelEventListener::GetPriorityDebugUI() - 1) // Give ImGui manager priority over the pass
            , AzFramework::InputTextEventListener(AzFramework::InputTextEventListener::GetPriorityDebugUI() - 1) // Give ImGui manager priority over the pass
            , m_tickHandlerFrameStart(*this)
            , m_tickHandlerFrameEnd(*this)
        {
            const ImGuiPassData* imguiPassData = RPI::PassUtils::GetPassData<ImGuiPassData>(descriptor);
            m_requestedAsDefaultImguiPass = imguiPassData != nullptr ? imguiPassData->m_isDefaultImGui : false;
        }

        ImGuiPass::~ImGuiPass()
        {
            if (!m_imguiInitialized)
            {
                return;
            }

            if (m_isDefaultImGuiPass)
            {
                ImGuiSystemRequestBus::Broadcast(&ImGuiSystemRequestBus::Events::RemoveDefaultImGuiPass, this);
            }

            ImGuiContext* contextToRestore = ImGui::GetCurrentContext();
            if (contextToRestore == m_imguiContext)
            {
                contextToRestore = nullptr; // Don't restore this context since it's being deleted.
            }

            ImGui::SetCurrentContext(m_imguiContext);
            ImGui::DestroyContext(m_imguiContext);
            m_imguiContext = nullptr;
            ImGui::SetCurrentContext(contextToRestore);

            AzFramework::InputTextEventListener::BusDisconnect();
            AzFramework::InputChannelEventListener::BusDisconnect();
        }

        bool ImGuiPass::IsEnabled() const
        {
            return ImGuiPassAvailable && Base::IsEnabled();
        }

        ImGuiContext* ImGuiPass::GetContext()
        {
            return m_imguiContext;
        }

        bool ImGuiPass::RenderDrawData(const ImDrawData& drawData)
        {
            if (!IsEnabled())
            {
                return false;
            }

            // Draw lists borrow ImGui's frame data. Discard submissions from any skipped render tick.
            const AZ::u64 renderTick = RPI::RPISystemInterface::Get()->GetCurrentTick();
            if (m_drawListsTick != renderTick)
            {
                m_drawLists.clear();
                m_drawListsTick = renderTick;
            }

            if (drawData.CmdListsCount > 0)
            {
                m_drawLists.insert(m_drawLists.end(), drawData.CmdLists.begin(), drawData.CmdLists.end());
            }
            return true;
        }

        ImGuiPass::TickHandlerFrameStart::TickHandlerFrameStart(ImGuiPass& imGuiPass)
            : m_imGuiPass(imGuiPass)
        {
            if constexpr (ImGuiPassAvailable)
            {
                TickBus::Handler::BusConnect();
            }
        }

        int ImGuiPass::TickHandlerFrameStart::GetTickOrder()
        {
            return AZ::ComponentTickBus::TICK_PRE_RENDER;
        }

        void ImGuiPass::TickHandlerFrameStart::OnTick(float deltaTime, [[maybe_unused]] AZ::ScriptTimePoint timePoint)
        {
            if (!m_imGuiPass.m_imguiContext)
            {
                return;
            }
            auto imguiContextScope = ImguiContextScope(m_imGuiPass.m_imguiContext);
            auto& io = ImGui::GetIO();
            io.DeltaTime = 1.0f / 60.0f;
            if (deltaTime > 0.0f)
            {
                io.DeltaTime = deltaTime;
            }
            ImGui::NewFrame();
        }

        ImGuiPass::TickHandlerFrameEnd::TickHandlerFrameEnd(ImGuiPass& imGuiPass)
            : m_imGuiPass(imGuiPass)
        {
            if constexpr (ImGuiPassAvailable)
            {
                TickBus::Handler::BusConnect();
            }
        }

        int ImGuiPass::TickHandlerFrameEnd::GetTickOrder()
        {
            // ImGui::NewFrame() processes the queued input (see ImGuiPass::OnInputChannelEventFiltered)
            // and must be paired with a call to
            // ImGui::EndFrame() (see ImGuiPass::TickHandlerFrameEnd::OnTick); if this is not called explicitly
            // then it will be called from inside ImGui::Render() (see ImGuiPass::SetupFrameGraphDependencies).
            //
            // ImGui::Render() gets called (indirectly) from OnSystemTick, so we cannot rely on it being paired
            // with a matching call to ImGui::NewFrame() that gets called from OnTick, because OnSystemTick and
            // OnTick can be called at different frequencies under some circumstances (namely from the editor).
            //
            // To account for this we must explicitly call ImGui::EndFrame() once a frame from OnTick to ensure
            // that every call to ImGui::NewFrame() has been matched with a call to ImGui::EndFrame(), but only
            // after ImGui::Render() has had the chance first (if so calling ImGui::EndFrame() again is benign).
            //
            // Because ImGui::Render() gets called (indirectly) from OnSystemTick, which usually happens at the
            // start of every frame, we give TickHandlerFrameEnd::OnTick() the order of TICK_FIRST such that it
            // will be called first on the regular tick bus, which is invoked immediately after the system tick.
            //
            // So while returning TICK_FIRST is incredibly counter-intuitive, hopefully that all explains why.
            return AZ::ComponentTickBus::TICK_FIRST;
        }

        void ImGuiPass::TickHandlerFrameEnd::OnTick([[maybe_unused]] float deltaTime, [[maybe_unused]] AZ::ScriptTimePoint timePoint)
        {
            if (!m_imGuiPass.m_imguiContext)
            {
                return;
            }

            auto imguiContextScope = ImguiContextScope(m_imGuiPass.m_imguiContext);
            ImGui::EndFrame();
        }

        bool ImGuiPass::OnInputTextEventFiltered(const AZStd::string& textUTF8)
        {
            if (!IsEnabled() || !m_imguiContext)
            {
                return false;
            }

            auto imguiContextScope = ImguiContextScope(m_imguiContext);
            auto& io = ImGui::GetIO();
            io.AddInputCharactersUTF8(textUTF8.c_str());
            return io.WantTextInput;
        }

        bool ImGuiPass::OnInputChannelEventFiltered(const AzFramework::InputChannel& inputChannel)
        {
            using namespace AzFramework;
            if (!IsEnabled() || !m_imguiContext || !GetRenderPipeline() || !GetRenderPipeline()->GetScene())
            {
                return false;
            }

            auto imguiContextScope = ImguiContextScope(m_imguiContext);
            ImGuiIO& io = ImGui::GetIO();
            const auto& channel = inputChannel.GetInputChannelId();
            const auto& device = inputChannel.GetInputDevice().GetInputDeviceId();

            if (InputDeviceKeyboard::IsKeyboardDevice(device))
            {
                if (const ImGuiKey key = ImGui::FindKeyboardKey(channel); key != ImGuiKey_None)
                {
                    ImGui::QueueKeyboardEvent(io, inputChannel, key);
                    return io.WantCaptureKeyboard;
                }
            }
            else if (InputDeviceGamepad::IsGamepadDevice(device))
            {
                if (const ImGuiKey key = ImGui::FindGamepadKey(channel); key != ImGuiKey_None)
                {
                    io.AddKeyAnalogEvent(key, inputChannel.IsActive(), inputChannel.GetValue());
                }
            }
            else if (InputDeviceMouse::IsMouseDevice(device))
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                ImGui::QueuePointerPosition(io, inputChannel, io.DisplaySize);

                if (channel == InputDeviceMouse::Movement::Z)
                {
                    const float MouseWheelDeltaScale = 1.0f / 120.0f; // based on WHEEL_DELTA in WinUser.h
                    io.AddMouseWheelEvent(0.0f, inputChannel.GetValue() * MouseWheelDeltaScale);
                    return io.WantCaptureMouse;
                }

                const auto& buttons = InputDeviceMouse::Button::All;
                for (int button = 0; button < 3; ++button)
                {
                    if (channel == buttons[button])
                    {
                        io.AddMouseButtonEvent(button, inputChannel.IsActive());
                        return io.WantCaptureMouse;
                    }
                }
                return channel == InputDeviceMouse::SystemCursorPosition && io.WantCaptureMouse;
            }
            else if (channel == InputDeviceTouch::Touch::Index0)
            {
                io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                ImGui::QueuePointerPosition(io, inputChannel, io.DisplaySize);
                io.AddMouseButtonEvent(0, inputChannel.IsActive());
                return io.WantCaptureMouse;
            }
            return false;
        }

        void ImGuiPass::InitializeImGui()
        {
            if (m_requestedAsDefaultImguiPass)
            {
                m_isDefaultImGuiPass = true;
                ImGuiSystemRequestBus::Broadcast(&ImGuiSystemRequestBus::Events::PushDefaultImGuiPass, this);
            }

            // This ImguiContextScope is just to ensure we set the imgui context to what it was previously at the end of this function
            // The nullptr param is irrelevant as the imgui context gets set to the new context in ImGui::CreateContext
            auto imguiContextScope = ImguiContextScope(nullptr);
            m_imguiContext = ImGui::CreateContext();
            ImGui::StyleColorsDark();

            auto& io = ImGui::GetIO();
            io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
#if defined(AZ_TRAIT_IMGUI_INI_FILENAME)
            io.IniFilename = AZ_TRAIT_IMGUI_INI_FILENAME;
#endif

            // ImGui IO Setup
            {
                // Touch input
                const AzFramework::InputDevice* inputDevice = nullptr;
                AzFramework::InputDeviceRequestBus::EventResult(inputDevice,
                    AzFramework::InputDeviceTouch::Id,
                    &AzFramework::InputDeviceRequests::GetInputDevice);

                if (inputDevice && inputDevice->IsSupported())
                {
                    io.ConfigFlags |= ImGuiConfigFlags_IsTouchScreen;
                }

                // Gamepad input
                inputDevice = nullptr;
                AzFramework::InputDeviceRequestBus::EventResult(inputDevice,
                    AzFramework::InputDeviceGamepad::IdForIndex0,
                    &AzFramework::InputDeviceRequests::GetInputDevice);
                if (inputDevice && inputDevice->IsSupported())
                {
                    io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
                    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
                }

                // Set initial display size to something reasonable (this will be updated in FramePrepare)
                io.DisplaySize.x = 1920;
                io.DisplaySize.y = 1080;
            }

            {
                m_shader = RPI::LoadCriticalShader(ImguiShaderFilePath);

                m_pipelineState = aznew RPI::PipelineStateForDraw;
                m_pipelineState->Init(m_shader);

                RHI::InputStreamLayoutBuilder layoutBuilder;
                layoutBuilder.AddBuffer()
                    ->Channel("POSITION", RHI::Format::R32G32_FLOAT)
                    ->Channel("UV", RHI::Format::R32G32_FLOAT)
                    ->Channel("COLOR", RHI::Format::R8G8B8A8_UNORM);
                layoutBuilder.AddBuffer(RHI::StreamStepFunction::PerInstance)
                    ->Channel("INSTANCE_DATA", RHI::Format::R32_UINT);
                m_pipelineState->InputStreamLayout() = layoutBuilder.End();

            }

            // Get shader resource group
            {
                auto perPassSrgLayout = m_shader->FindShaderResourceGroupLayout(RPI::SrgBindingSlot::Pass);
                if (!perPassSrgLayout)
                {
                    AZ_Error(PassName, false, "Failed to get shader resource group layout");
                    return;
                }

                m_resourceGroup = RPI::ShaderResourceGroup::Create(m_shader->GetAsset(), m_shader->GetSupervariantIndex(), perPassSrgLayout->GetName());
                if (!m_resourceGroup)
                {
                    AZ_Error(PassName, false, "Failed to create shader resource group");
                    return;
                }
            }

            // Find or create font atlas
            io.Fonts->AddFontDefaultBitmap();
            const char* FontAtlasName = "ImGuiFontAtlas";
            m_fontAtlas = Data::InstanceDatabase<RPI::StreamingImage>::Instance().Find(Data::InstanceId::CreateName(FontAtlasName));
            if (!m_fontAtlas)
            {
                uint8_t* pixels;
                int32_t width = 0;
                int32_t height = 0;

                io.Fonts->GetTexDataAsRGBA32(&pixels, &width, &height);

                const uint32_t pixelDataSize = width * height * 4;

                RHI::Size imageSize;
                imageSize.m_width = aznumeric_cast<uint32_t>(width);
                imageSize.m_height = aznumeric_cast<uint32_t>(height);

                Data::Instance<RPI::StreamingImagePool> streamingImagePool = RPI::ImageSystemInterface::Get()->GetSystemStreamingPool();

                // CreateFromCpuData will add the image to the instance database.
                m_fontAtlas = RPI::StreamingImage::CreateFromCpuData(*streamingImagePool, RHI::ImageDimension::Image2D, imageSize, RHI::Format::R8G8B8A8_UNORM_SRGB, pixels, pixelDataSize, Uuid::CreateName(FontAtlasName));
                AZ_Error(PassName, m_fontAtlas, "Failed to initialize the ImGui font image!");
            }
            else
            {
                io.Fonts->Build();
            }

            const uint32_t fontTextureIndex = 0;
            m_resourceGroup->SetImage(m_texturesIndex, m_fontAtlas, fontTextureIndex);
            io.Fonts->SetTexID(ImGui::FontTextureId);

            // ImGuiPass will support binding 16 textures at most per frame. 
            const uint32_t instanceData[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
            RPI::CommonBufferDescriptor desc;
            desc.m_poolType = RPI::CommonBufferPoolType::StaticInputAssembly;
            desc.m_bufferName = "InstanceBuffer";
            desc.m_elementSize = 4;
            desc.m_byteCount = 64;
            desc.m_bufferData = instanceData;
            m_instanceBuffer = RPI::BufferSystemInterface::Get()->CreateBufferFromCommonPool(desc);
            m_instanceBufferView = RHI::StreamBufferView(
                *m_instanceBuffer->GetRHIBuffer(),
                0,
                aznumeric_cast<uint32_t>(desc.m_byteCount),
                aznumeric_cast<uint32_t>(desc.m_elementSize));

            ImGui::NewFrame();
            AzFramework::InputChannelEventListener::Connect();
            AzFramework::InputTextEventListener::Connect();
        }

        void ImGuiPass::InitializeInternal()
        {
            Base::InitializeInternal();
            if constexpr (!ImGuiPassAvailable)
            {
                return;
            }
            if (!m_imguiInitialized)
            {
                InitializeImGui();
                m_imguiInitialized = true;
            }

            // Set output format and finalize pipeline state
            m_pipelineState->SetOutputFromPass(this);
            m_pipelineState->Finalize();
        }

        void ImGuiPass::FrameBeginInternal(FramePrepareParams params)
        {
            auto imguiContextScope = ImguiContextScope(m_imguiContext);

            m_viewportWidth = static_cast<uint32_t>(params.m_viewportState.m_maxX - params.m_viewportState.m_minX);
            m_viewportHeight = static_cast<uint32_t>(params.m_viewportState.m_maxY - params.m_viewportState.m_minY);

            auto& io = ImGui::GetIO();
            io.DisplaySize.x = AZStd::max<float>(1.0f, static_cast<float>(m_viewportWidth));
            io.DisplaySize.y = AZStd::max<float>(1.0f, static_cast<float>(m_viewportHeight));

            Matrix4x4 projectionMatrix =
                Matrix4x4::CreateFromRows(
                    AZ::Vector4(2.0f / m_viewportWidth, 0.0f, 0.0f, -1.0f),
                    AZ::Vector4(0.0f, -2.0f / m_viewportHeight, 0.0f, 1.0f),
                    AZ::Vector4(0.0f, 0.0f, 0.5f, 0.5f),
                    AZ::Vector4(0.0f, 0.0f, 0.0f, 1.0f));

            m_resourceGroup->SetConstant(m_projectionMatrixIndex, projectionMatrix);

            m_viewportState = params.m_viewportState;

            Base::FrameBeginInternal(params);
        }

        void ImGuiPass::SetupFrameGraphDependencies(RHI::FrameGraphInterface frameGraph)
        {
            Base::SetupFrameGraphDependencies(frameGraph);
            auto imguiContextScope = ImguiContextScope(m_imguiContext);
            ImGui::Render();
            RenderDrawData(*ImGui::GetDrawData());
            uint32_t drawCount = UpdateImGuiResources();
            frameGraph.SetEstimatedItemCount(drawCount);

            m_drawInfos.NextBuffer();
            m_drawInfos.Get().clear();
            m_drawInfos.Get().reserve(drawCount);
        }

        void ImGuiPass::CompileResources([[maybe_unused]] const RHI::FrameGraphCompileContext& context)
        {
            // Create all the DrawIndexeds so they can be submitted in parallel on BuildCommandListInternal()
            uint32_t vertexOffset = 0;
            uint32_t indexOffset = 0;
            
            m_userTextures.clear();
            for (const ImDrawList* drawList : m_drawLists)
            {
                for (const ImDrawCmd& drawCmd : drawList->CmdBuffer)
                {
                    AZ_Assert(drawCmd.UserCallback == nullptr, "ImGui UserCallbacks are not supported by the ImGui Pass");
                    uint32_t scissorMaxX = static_cast<uint32_t>(drawCmd.ClipRect.z);
                    uint32_t scissorMaxY = static_cast<uint32_t>(drawCmd.ClipRect.w);

                    //scissorMaxX/scissorMaxY can be a frame stale from imgui (ImGui::NewFrame runs after this) hence we clamp it to viewport bounds
                    //otherwise it is possible to have a frame where scissor bounds can be bigger than window's bounds if we resize the window
                    scissorMaxX = AZStd::min(scissorMaxX, m_viewportWidth);
                    scissorMaxY = AZStd::min(scissorMaxY, m_viewportHeight);

                    uint32_t index = 0;
                    const ImTextureID textureId = drawCmd.GetTexID();
                    if (textureId != ImTextureID_Invalid && textureId != ImGui::FontTextureId)
                    {
                        auto* image = reinterpret_cast<RPI::StreamingImage*>(textureId);
                        if (const auto texture = m_userTextures.find(image); texture != m_userTextures.end())
                        {
                            index = texture->second;
                        }
                        else if (m_userTextures.size() < MaxUserTextures)
                        {
                            // Texture index 0 is reserved for the font atlas.
                            index = aznumeric_cast<uint32_t>(m_userTextures.size() + 1);
                            m_userTextures[image] = index;
                        }
                        else
                        {
                            AZ_Warning("ImGuiPass", false, "The maximum number of textures ImGui can render per frame is %d", MaxUserTextures);
                        }
                    }

                    RHI::GeometryView geometryView{ RHI::MultiDevice::AllDevices };
                    geometryView.SetDrawArguments(RHI::DrawIndexed(vertexOffset + drawCmd.VtxOffset, drawCmd.ElemCount, indexOffset + drawCmd.IdxOffset));
                    geometryView.SetIndexBufferView(m_indexBufferView);
                    geometryView.AddStreamBufferView(m_vertexBufferView[0]);
                    geometryView.AddStreamBufferView(m_vertexBufferView[1]);

                    m_drawInfos.Get().push_back({
                        RHI::DrawInstanceArguments(1, index),
                        geometryView,
                        RHI::Scissor(
                            static_cast<int32_t>(drawCmd.ClipRect.x),
                            static_cast<int32_t>(drawCmd.ClipRect.y),
                            scissorMaxX,
                            scissorMaxY)
                    });
                }
                indexOffset += drawList->IdxBuffer.size();
                vertexOffset += drawList->VtxBuffer.size();
            }
            m_drawLists.clear();

            for (auto& [streamingImage, index] : m_userTextures)
            {
                m_resourceGroup->SetImage(m_texturesIndex, streamingImage, index);
            }
            m_resourceGroup->Compile();
        }

        void ImGuiPass::BuildCommandListInternal(const RHI::FrameGraphExecuteContext& context)
        {
            AZ_PROFILE_SCOPE(AzRender, "ImGuiPass: BuildCommandListInternal");

            context.GetCommandList()->SetViewport(m_viewportState);
            context.GetCommandList()->SetShaderResourceGroupForDraw(*m_resourceGroup->GetRHIShaderResourceGroup()->GetDeviceShaderResourceGroup(context.GetDeviceIndex()));

            for (uint32_t i = context.GetSubmitRange().m_startIndex; i < context.GetSubmitRange().m_endIndex; ++i)
            {
                DrawInfo& drawInfo = m_drawInfos.Get().at(i);
                RHI::DeviceDrawItem drawItem;
                drawItem.m_drawInstanceArgs = drawInfo.m_drawInstanceArgs;
                drawItem.m_geometryView = drawInfo.m_geometryView.GetDeviceGeometryView(context.GetDeviceIndex());
                drawItem.m_streamIndices = drawInfo.m_geometryView.GetFullStreamBufferIndices();
                drawItem.m_pipelineState = m_pipelineState->GetRHIPipelineState()->GetDevicePipelineState(context.GetDeviceIndex()).get();
                drawItem.m_scissorsCount = 1;
                drawItem.m_scissors = &drawInfo.m_scissor;

                context.GetCommandList()->Submit(drawItem, i);
            }
        }

        uint32_t ImGuiPass::UpdateImGuiResources()
        {
            AZ_PROFILE_SCOPE(AzRender, "ImGuiPass: UpdateImGuiResources");

            constexpr uint32_t indexSize = aznumeric_cast<uint32_t>(sizeof(ImDrawIdx));
            constexpr uint32_t vertexSize = aznumeric_cast<uint32_t>(sizeof(ImDrawVert));

            uint32_t totalIdxBufferSize = 0;
            uint32_t totalVtxBufferSize = 0;
            for (const ImDrawList* drawList : m_drawLists)
            {
                totalIdxBufferSize += drawList->IdxBuffer.size() * indexSize;
                totalVtxBufferSize += drawList->VtxBuffer.size() * vertexSize;
            }

            if (totalIdxBufferSize == 0)
            {
                m_drawLists.clear();
                return 0; // Nothing to draw.
            }

            auto vertexBuffer = RPI::DynamicDrawInterface::Get()->GetDynamicBuffer(totalVtxBufferSize, RHI::Alignment::InputAssembly);
            auto indexBuffer = RPI::DynamicDrawInterface::Get()->GetDynamicBuffer(totalIdxBufferSize, RHI::Alignment::InputAssembly);

            if (!vertexBuffer || !indexBuffer)
            {
                m_drawLists.clear();
                return 0;
            }

            auto indexBufferDataAddress = indexBuffer->GetBufferAddress();
            auto vertexBufferDataAddress = vertexBuffer->GetBufferAddress();

            uint32_t drawCount = 0;
            uint32_t indexBufferOffset = 0;
            uint32_t vertexBufferOffset = 0;

            for (const ImDrawList* drawList : m_drawLists)
            {
                const uint32_t indexBufferByteSize = drawList->IdxBuffer.size() * indexSize;
                for(auto [deviceIndex, indexBufferData] : indexBufferDataAddress)
                {
                    memcpy(static_cast<ImDrawIdx*>(indexBufferData) + indexBufferOffset, drawList->IdxBuffer.Data, indexBufferByteSize);
                }
                indexBufferOffset += drawList->IdxBuffer.size();

                const uint32_t vertexBufferByteSize = drawList->VtxBuffer.size() * vertexSize;
                for(auto [deviceIndex, vertexBufferData] : vertexBufferDataAddress)
                {
                    memcpy(static_cast<ImDrawVert*>(vertexBufferData) + vertexBufferOffset, drawList->VtxBuffer.Data, vertexBufferByteSize);
                }
                vertexBufferOffset += drawList->VtxBuffer.size();

                drawCount += drawList->CmdBuffer.size();
            }

            static_assert(indexSize == 2, "Expected index size from ImGui to be 2 to match RHI::IndexFormat::Uint16");
            m_indexBufferView = indexBuffer->GetIndexBufferView(RHI::IndexFormat::Uint16);
            m_vertexBufferView[0] = vertexBuffer->GetStreamBufferView(vertexSize);
            m_vertexBufferView[1] = m_instanceBufferView;

            RHI::ValidateStreamBufferViews(m_pipelineState->ConstDescriptor().m_inputStreamLayout, m_vertexBufferView);

            return drawCount;
        }

    } // namespace Render
} // namespace AZ
