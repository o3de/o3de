/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Atom/RHI.Edit/DxcCompiler.h>
#include <Atom/RHI.Edit/Utils.h>
#include <AzCore/Debug/Trace.h>
#include <Atom_RHI_Traits_Platform.h>
#include <AzCore/Math/Uuid.h>
#include <AzCore/Module/DynamicModuleHandle.h>
#include <AzCore/Settings/SettingsRegistry.h>
#include <AzCore/std/containers/unordered_set.h>
#include <AzCore/std/string/conversions.h>
#include <AzCore/StringFunc/StringFunc.h>
#include <AzCore/Utils/Utils.h>
#include <cstring>
#include <spirv-tools/libspirv.hpp>
#include <spirv/unified1/spirv.hpp>

#if defined(AZ_TRAIT_DXC_USE_NATIVE_COM)
#include <AzCore/PlatformIncl.h>
#include <wrl/client.h>
#include <dxc/dxcapi.h>
#else
// WinAdapter declares its own GUID on Unix. Keep it distinct from AzCore's GUID typedef.
#define GUID DxcGuid
#include <dxc/dxcapi.h>
#undef GUID
#endif

namespace AZ::RHI
{
    namespace
    {
#ifdef AZ_TRAIT_DXC_USE_NATIVE_COM
        template<typename T>
        using ComPtr = Microsoft::WRL::ComPtr<T>;
#else
        template<typename T>
        using ComPtr = CComPtr<T>;
#endif

        constexpr AZStd::string_view PreciseMarker = "__azsl$precise";

        IO::Path GetDxcLibraryDirectory()
        {
            AZStd::string directory;
            const auto* registry = SettingsRegistry::Get();
            if (!registry || !registry->Get(directory, "/O3DE/Atom/DxcOverridePath") || directory.empty())
            {
                directory = "Builders/DXC";
            }
            return IO::Path(AZ::Utils::GetExecutableDirectory()) / directory;
        }

        DxcCreateInstanceProc LoadCompiler()
        {
            const IO::Path directory = GetDxcLibraryDirectory();
            static const auto library = DynamicModuleHandle::Create((directory / "dxcompiler").c_str());
            if (!library || !library->Load())
            {
                AZ_Error("DXC", false, "Could not load DXC from '%s'", directory.c_str());
                return nullptr;
            }

            const auto create = library->GetFunction<DxcCreateInstanceProc>("DxcCreateInstance");
            if (!create)
            {
                AZ_Error("DXC", false, "Could not find DxcCreateInstance in '%s'", library->GetFilename());
                library->Unload();
            }
            return create;
        }

        DxcCreateInstanceProc GetFactory()
        {
            static const auto create = LoadCompiler();
            return create;
        }

        template<typename T, typename Element>
        bool ReadResult(const ComPtr<T>& result, AZStd::vector<Element>& code)
        {
            HRESULT status;
            const bool success = SUCCEEDED(result->GetStatus(&status)) && SUCCEEDED(status);
            ComPtr<IDxcBlobEncoding> errors;
            const bool hasDiagnostics = SUCCEEDED(result->GetErrorBuffer(&errors)) && errors;
            if (hasDiagnostics && errors->GetBufferSize())
            {
                const char* text = static_cast<const char*>(errors->GetBufferPointer());
                const int length = static_cast<int>(errors->GetBufferSize());
                AZ_Error("DXC", success, "%.*s", length, text);
                AZ_Warning("DXC", !success, "%.*s", length, text);
            }
            if (!success)
            {
                return false;
            }

            ComPtr<IDxcBlob> object;
            if (FAILED(result->GetResult(&object)) || !object)
            {
                return false;
            }

            const size_t size = object->GetBufferSize();
            if (!size || size % sizeof(Element))
            {
                AZ_Error("DXC", false, "Invalid compiler output size of %zu bytes", size);
                return false;
            }
            code.resize_no_construct(size / sizeof(Element));
            memcpy(code.data(), object->GetBufferPointer(), size);
            return true;
        }

        // Match DXC's target and buffer layout when validating the edited module.
        spv_target_env GetValidationEnvironment(
            AZStd::span<const AZStd::string> arguments,
            spvtools::ValidatorOptions& options)
        {
            spv_target_env environment = SPV_ENV_VULKAN_1_0;
            constexpr AZStd::string_view target = "-fspv-target-env=";
            bool useScalarLayout = false;
            bool useGlLayout = false;
            for (const AZStd::string& argument : arguments)
            {
                useScalarLayout |= argument == "-fvk-use-dx-layout" || argument == "-fvk-use-scalar-layout";
                useGlLayout |= argument == "-fvk-use-gl-layout";
                if (argument.starts_with(target))
                {
                    // DXC and SPIRV-Tools use different names for these two environments.
                    const char* name = argument.c_str() + target.size();
                    if (AZStd::string_view(name) == "vulkan1.1spirv1.4")
                    {
                        environment = SPV_ENV_VULKAN_1_1_SPIRV_1_4;
                    }
                    else if (AZStd::string_view(name) == "universal1.5")
                    {
                        environment = SPV_ENV_UNIVERSAL_1_5;
                    }
                    else
                    {
                        spvParseTargetEnv(name, &environment);
                    }
                }
            }
            options.SetScalarBlockLayout(useScalarLayout);
            options.SetRelaxBlockLayout(!useScalarLayout && !useGlLayout);
            return environment;
        }

        bool MatchesSpirvString(const AZ::u32* words, size_t wordCount, AZStd::string_view expected)
        {
            // The terminator always occupies a byte in the last word, even for a word-aligned string.
            const auto* text = reinterpret_cast<const char*>(words);
            return wordCount == expected.size() / sizeof(AZ::u32) + 1
                && text[expected.size()] == '\0' && AZStd::string_view(text, expected.size()) == expected;
        }

        bool FinalizeDxcSpirv(
            const DxcRequest& request,
            AZStd::vector<AZ::u32>& words,
            DxcOutput& result)
        {
            if (words.size() < 5 || words.front() != spv::MagicNumber)
            {
                return false;
            }

            // A field can inherit or override its semantic. Only the final BuiltIn identifies Position.
            constexpr AZStd::string_view extension = "SPV_GOOGLE_hlsl_functionality1";
            AZStd::unordered_set<AZ::u32> positions;
            AZStd::unordered_set<AZ::u32> invariants;
            AZStd::vector<size_t> markers;
            size_t extensionOffset = 0;
            bool keepExtension = false;
            for (size_t i = 5; i < words.size();)
            {
                AZ::u32* op = words.data() + i;
                const AZ::u32 count = op[0] >> spv::WordCountShift;
                const auto code = static_cast<spv::Op>(op[0] & spv::OpCodeMask);
                if (!count || count > words.size() - i)
                {
                    return false;
                }

                switch (code)
                {
                case spv::OpTypeImage:
                {
                    if (count < 9)
                    {
                        return false;
                    }
                    // Some Android drivers crash on storage textures with an unknown Depth operand.
                    const auto dimension = op[3];
                    auto& depth = op[4];
                    const auto sampled = op[7];
                    if (request.m_fixStorageImageDepth && sampled == 2 && depth == 2
                        && (dimension == spv::Dim1D || dimension == spv::Dim2D || dimension == spv::Dim3D))
                    {
                        depth = 0;
                    }
                    break;
                }

                case spv::OpDecorate:
                    if (count == 4 && op[2] == spv::DecorationBuiltIn && op[3] == spv::BuiltInPosition)
                    {
                        positions.insert(op[1]);
                    }
                    if (count == 3 && op[2] == spv::DecorationInvariant)
                    {
                        invariants.insert(op[1]);
                    }
                    [[fallthrough]];
                case spv::OpDecorateId:
                    keepExtension |= count >= 3 && op[2] == spv::DecorationCounterBuffer;
                    break;

                case spv::OpDecorateString:
                    if (count >= 4 && op[2] == spv::DecorationUserSemantic && MatchesSpirvString(op + 3, count - 3, PreciseMarker))
                    {
                        markers.push_back(i);
                        break;
                    }
                    [[fallthrough]];
                case spv::OpMemberDecorateString:
                    keepExtension = true;
                    break;

                case spv::OpExtension:
                    if (MatchesSpirvString(op + 1, count - 1, extension))
                    {
                        extensionOffset = i;
                    }
                    break;

                case spv::OpBranch:
                case spv::OpBranchConditional:
                case spv::OpSwitch:
                    ++result.m_branchCount;
                    break;

                default:
                    break;
                }
                i += count;
            }

            // Consume the private markers backwards so the earlier instruction offsets stay valid.
            for (auto it = markers.rbegin(); it != markers.rend(); ++it)
            {
                auto op = words.begin() + *it;
                const auto end = op + (op[0] >> spv::WordCountShift);
                if (positions.contains(op[1]) && invariants.insert(op[1]).second)
                {
                    op[0] = (3u << spv::WordCountShift) | spv::OpDecorate;
                    op[2] = spv::DecorationInvariant;
                    op += 3;
                }
                words.erase(op, end);
            }
            if (!markers.empty() && extensionOffset && !keepExtension)
            {
                auto op = words.begin() + extensionOffset;
                words.erase(op, op + (*op >> spv::WordCountShift));
            }

            spvtools::ValidatorOptions options;
            spvtools::SpirvTools tools(GetValidationEnvironment(request.m_arguments, options));
            tools.SetMessageConsumer([](spv_message_level_t level, const char*, const spv_position_t& position, const char* text)
            {
                AZ_Error("DXC", level > SPV_MSG_ERROR, "SPIR-V validation failed at instruction %zu. %s", position.index, text);
                AZ_Warning("DXC", level != SPV_MSG_WARNING, "SPIR-V warning at instruction %zu. %s", position.index, text);
            });
            if (!tools.Validate(words.data(), words.size(), options))
            {
                return false;
            }

            if (request.m_disassemble)
            {
                std::string listing;
                if (!tools.Disassemble(words.data(), words.size(), &listing))
                {
                    return false;
                }
                result.m_listing.assign(listing.data(), listing.size());
            }

            result.m_byteCode.resize_no_construct(words.size() * sizeof(AZ::u32));
            memcpy(result.m_byteCode.data(), words.data(), result.m_byteCode.size());
            return true;
        }
    }

    bool CompileDxc(const DxcRequest& request, DxcOutput& output)
    {
        output = {};
        const char* profile = GetDxcTargetProfile(request.m_stage);
        const auto create = GetFactory();
        if (!profile || !create)
        {
            return false;
        }

        const auto source = LoadFileString(request.m_source.c_str());
        if (!source)
        {
            AZ_Error("DXC", false, "%s", source.GetError().c_str());
            return false;
        }
        const auto& hlsl = source.GetValue();

        // Keep the converted strings stable while DXC references the source name, profile, entry point and user arguments.
        AZStd::vector<AZStd::wstring> wideArguments;
        wideArguments.reserve(request.m_arguments.size() + 3);
        AZStd::vector<LPCWSTR> arguments;
        arguments.reserve(request.m_arguments.size() + 6);
        auto append = [&wideArguments, &arguments](AZStd::string_view arg)
        {
            auto& wide = wideArguments.emplace_back();
            AZStd::to_wstring(wide, arg);
            arguments.push_back(wide.c_str());
        };

        // DXC can misinterpret a non-ASCII virtual source name even when compiling a UTF-8 buffer.
        if (AZ::StringFunc::Utf8::CheckNonAsciiChar(request.m_source.Native()))
        {
            const auto id = Uuid::CreateName(request.m_source.Native()).ToFixedString(false, false);
            append(AZStd::string::format("%s.hlsl", id.c_str()));
        }
        else
        {
            append(request.m_source.Native());
        }
        arguments.push_back(L"-T");
        append(profile);
        if (!request.m_entryPoint.empty())
        {
            arguments.push_back(L"-E");
            append(request.m_entryPoint);
        }

        if (request.m_target == DxcTarget::Spirv
            && AZStd::find(request.m_arguments.begin(), request.m_arguments.end(), "-spirv") == request.m_arguments.end())
        {
            arguments.push_back(L"-spirv");
        }
        bool explicitExtensions = false;
        for (AZStd::string_view argument : request.m_arguments)
        {
            explicitExtensions |= argument.starts_with("-fspv-extension=") || argument.starts_with("/fspv-extension=");
            append(argument);
        }
        // DXC restricts extensions only when a list is supplied. The temporary marker needs this extension.
        if (request.m_target == DxcTarget::Spirv && explicitExtensions && hlsl.find(PreciseMarker) != AZStd::string::npos)
        {
            arguments.push_back(L"-fspv-extension=SPV_GOOGLE_hlsl_functionality1");
        }

        const DxcBuffer input = {
            .Ptr = hlsl.data(),
            .Size = hlsl.size(),
            .Encoding = DXC_CP_UTF8,
        };
        ComPtr<IDxcCompiler3> compiler;
        if (FAILED(create(CLSID_DxcCompiler, IID_PPV_ARGS(&compiler))))
        {
            AZ_Error("DXC", false, "Could not create the compiler for '%s' (%s)", request.m_source.c_str(), profile);
            return false;
        }

        ComPtr<IDxcResult> result;
        const HRESULT compileStatus = compiler->Compile(&input, arguments.data(), static_cast<AZ::u32>(arguments.size()), nullptr, IID_PPV_ARGS(&result));
        if (FAILED(compileStatus) || !result)
        {
            AZ_Error("DXC", false, "Compiler returned no result for '%s' (%s)", request.m_source.c_str(), profile);
            return false;
        }

        if (request.m_target == DxcTarget::Spirv)
        {
            AZStd::vector<AZ::u32> words;
            if (!ReadResult(result, words))
            {
                AZ_Error("DXC", false, "Compilation failed for '%s' (%s)", request.m_source.c_str(), profile);
                return false;
            }
            return FinalizeDxcSpirv(request, words, output);
        }

        if (!ReadResult(result, output.m_byteCode))
        {
            AZ_Error("DXC", false, "Compilation failed for '%s' (%s)", request.m_source.c_str(), profile);
            return false;
        }

        // A successful DXC invocation can also produce SPIR-V, a listing or a root signature.
        const DxcBuffer compiled = {
            output.m_byteCode.data(),
            output.m_byteCode.size(),
            0,
        };
        ComPtr<IDxcUtils> utils;
        void* dxil = nullptr;
        AZ::u32 size = 0;
        if (result->PrimaryOutput() != DXC_OUT_OBJECT
            || FAILED(create(CLSID_DxcUtils, IID_PPV_ARGS(&utils)))
            || FAILED(utils->GetDxilContainerPart(&compiled, DXC_PART_DXIL, &dxil, &size))
            || !size)
        {
            AZ_Error("DXC", false, "Expected executable DXIL for '%s'", request.m_source.c_str());
            output = {};
            return false;
        }

        if (result->HasOutput(DXC_OUT_PDB))
        {
            ComPtr<IDxcBlob> symbols;
            if (FAILED(result->GetOutput(DXC_OUT_PDB, IID_PPV_ARGS(&symbols), nullptr)) || !symbols)
            {
                return false;
            }
            const auto* data = static_cast<const AZStd::byte*>(symbols->GetBufferPointer());
            output.m_symbols.assign(data, data + symbols->GetBufferSize());
        }

        if (request.m_disassemble)
        {
            ComPtr<IDxcResult> disassembly;
            if (FAILED(compiler->Disassemble(&compiled, IID_PPV_ARGS(&disassembly))) || !disassembly)
            {
                return false;
            }
            ComPtr<IDxcBlobUtf8> listing;
            if (FAILED(disassembly->GetOutput(DXC_OUT_DISASSEMBLY, IID_PPV_ARGS(&listing), nullptr)) || !listing)
            {
                return false;
            }
            output.m_listing.assign(listing->GetStringPointer(), listing->GetStringLength());
        }
        return true;
    }

    bool ValidateDxilWithDxc(AZStd::vector<AZ::u8>& byteCode)
    {
        const auto create = GetFactory();
        if (!create || byteCode.size() > UINT32_MAX)
        {
            return false;
        }

        ComPtr<IDxcUtils> utils;
        if (FAILED(create(CLSID_DxcUtils, IID_PPV_ARGS(&utils))))
        {
            return false;
        }

        ComPtr<IDxcValidator> validator;
        if (FAILED(create(CLSID_DxcValidator, IID_PPV_ARGS(&validator))))
        {
            return false;
        }

        ComPtr<IDxcBlobEncoding> blob;
        if (FAILED(utils->CreateBlob(byteCode.data(), static_cast<AZ::u32>(byteCode.size()), 0, &blob)))
        {
            return false;
        }

        ComPtr<IDxcOperationResult> result;
        if (FAILED(validator->Validate(blob.operator->(), DxcValidatorFlags_InPlaceEdit, &result)) || !result)
        {
            return false;
        }
        return ReadResult(result, byteCode);
    }
}
