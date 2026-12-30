/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzTest/AzTest.h>
#include <AzTest/Utils.h>
#include <AzCore/UnitTest/TestTypes.h>

#include "Common/ShaderBuilderTestFixture.h"

#include <AzslCompiler.h>
#include <ShaderBuilderUtility.h>

namespace UnitTest
{
    using namespace AZ;

    // The main purpose of this class is to test ShaderBuilderUtility functions
    class ShaderBuilderUtilityTests : public ShaderBuilderTestFixture
    {
    }; // class ShaderBuilderUtilityTests

    void ExpectHasIncludeFile(const AZStd::vector<AZStd::string> fileList, bool shouldExist, const char* filePath)
    {
        //We must normalize because internally AZ::ShaderBuilder::ShaderBuilderUtility::IncludedFilesParser
        // always returns normalized paths.
        AZStd::string filePathNormalized(filePath);
        AzFramework::StringFunc::Path::Normalize(filePathNormalized);
        auto it = AZStd::find(fileList.begin(), fileList.end(), filePathNormalized);
        if (shouldExist)
        {
            EXPECT_TRUE(it != fileList.end()) << "Could not find path '" << filePath << "' in the include list.";
        }
        else
        {
            EXPECT_TRUE(it == fileList.end()) << "Path '" << filePath << "' should not be in the include list.";
        }
    }

    TEST_F(ShaderBuilderUtilityTests, ContractsRequireLayoutsAndCountOnlyColorAttachments)
    {
        AZ::Test::ScopedAutoTempDirectory temp;
        namespace Products = ShaderBuilder::ShaderBuilderUtility::AzslSubProducts;
        const auto streamless = AZ::Test::CreateTestFile(temp, "valid.json", R"({
            "inputLayouts":[{"entry":"Main","streams":[]}]
        })");
        const auto nested = AZ::Test::CreateTestFile(temp, "nested.json", R"({
            "inputLayouts":[]
        })");
        ASSERT_TRUE(streamless);
        ASSERT_TRUE(nested);
        const auto missing = temp.Resolve("missing.json");
        const auto pixel = AZ::Test::CreateTestFile(temp, "pixel.json", R"({
            "outputLayouts":[{"entry":"Main","renderTargets":[
                {"semanticName":"sv_target","semanticIndex":2,"cols":4},
                {"semanticIndex":0,"semanticName":"SV_Target","cols":0},
                {"semanticName":"SV_Coverage","cols":1},
                {"semanticName":"SV_StencilRef","cols":1}
            ]}]
        })");
        ASSERT_TRUE(pixel);
        const auto srg = AZ::Test::CreateTestFile(temp, "srg.json", R"({"ShaderResourceGroups":[]})");
        const auto options = AZ::Test::CreateTestFile(temp, "options.json", R"({"ShaderOptions":[],"specializationConstants":false})");
        const auto bindings = AZ::Test::CreateTestFile(temp, "bindings.json", "{}");
        ASSERT_TRUE(srg);
        ASSERT_TRUE(options);
        ASSERT_TRUE(bindings);

        ShaderBuilder::AzslCompiler compiler("test.azsl", ".");
        RPI::ShaderSourceData::ProgramSettings program;
        program.m_entryPoints = { { "Main", RPI::ShaderStageType::Vertex } };
        Products::Paths paths(Products::Paths::capacity());
        paths[Products::srg] = srg->c_str();
        paths[Products::options] = options->c_str();
        paths[Products::bindingdep] = bindings->c_str();
        paths[Products::om] = missing.c_str();
        auto load = [&](const char* input)
        {
            paths[Products::ia] = input;
            ShaderBuilder::AzslData data;
            return ShaderBuilder::ShaderBuilderUtility::LoadAzslReflection(compiler, program, paths, data);
        };
        EXPECT_TRUE(load(streamless->c_str()));
        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(load(nested->c_str()));
        EXPECT_FALSE(load(missing.c_str()));
        program.m_entryPoints.front().m_type = RPI::ShaderStageType::Fragment;
        EXPECT_FALSE(load(streamless->c_str()));
        AZ_TEST_STOP_TRACE_SUPPRESSION(5);

        paths[Products::ia] = streamless->c_str();
        paths[Products::om] = pixel->c_str();
        ShaderBuilder::AzslData data;
        ASSERT_TRUE(ShaderBuilder::ShaderBuilderUtility::LoadAzslReflection(compiler, program, paths, data));
        const auto& colors = data.m_outputContract.m_requiredColorAttachments;
        ASSERT_EQ(3, colors.size());
        EXPECT_EQ(1, colors[0].m_componentCount);
        EXPECT_EQ(0, colors[1].m_componentCount);
        EXPECT_EQ(4, colors[2].m_componentCount);
    }

    TEST_F(ShaderBuilderUtilityTests, ShaderOptionsRequireBooleanSpecializationMode)
    {
        ShaderBuilder::AzslCompiler compiler("test.azsl", ".");
        bool specialize = false;
        auto parse = [&](const char* json)
        {
            rapidjson::Document input;
            input.Parse(json);
            auto layout = RPI::ShaderOptionGroupLayout::Create();
            return compiler.ParseOptionsPopulateOptionGroupLayout(input, layout, specialize);
        };
        ASSERT_TRUE(parse(R"({
            "ShaderOptions":[{"name":"Quality","kind":"predefined","type":"?int","values":["0","7"],"range":true,"defaultValue":"1","keyOffset":0,"keySize":3,"order":0,"specializationId":0}],
            "specializationConstants":true
        })"));
        EXPECT_TRUE(specialize);
        ASSERT_TRUE(parse(R"({"ShaderOptions":[],"specializationConstants":false})"));
        EXPECT_FALSE(specialize);
        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(parse(R"({"ShaderOptions":[],"specializationConstants":1})"));
        EXPECT_FALSE(parse(R"({"ShaderOptions":[]})"));
        AZ_TEST_STOP_TRACE_SUPPRESSION(2);
    }

    TEST_F(ShaderBuilderUtilityTests, EntryPointsKeepTheFirstLayoutForEachDeclaredName)
    {
        rapidjson::Document input;
        input.Parse(R"({
            "inputLayouts": [
                { "entry": "Helper", "numthreads": [null] },
                { "entry": "Empty", "streams": [] },
                { "entry": "Empty", "numthreads": [2, 1, 1] },
                { "entry": "CS", "numthreads": [1, 1, 1] },
                { "entry": "CS", "numthreads": [2, 1, 1] },
                { "entry": "GS", "streams": [], "maxvertexcount": [3] }
            ]
        })");
        ShaderBuilder::AzslCompiler compiler("test.azsl", ".");
        RPI::ShaderSourceData::ProgramSettings program;
        program.m_entryPoints = {
            { "Empty", RPI::ShaderStageType::Compute },
            { "CS", RPI::ShaderStageType::Compute },
            { "GS", RPI::ShaderStageType::Geometry },
            { "Nested", RPI::ShaderStageType::Fragment },
        };
        ShaderBuilder::ShaderEntryPoints entries;
        ASSERT_TRUE(compiler.ParseEntryPoints(input, program, entries));
        ASSERT_EQ(4, entries.size());
        EXPECT_FALSE(entries.contains("Helper"));
        ASSERT_TRUE(entries.at("Empty").m_attributes);
        EXPECT_TRUE(entries.at("Empty").m_attributes->empty());
        const auto& compute = entries.at("CS");
        ASSERT_TRUE(compute.m_attributes);
        const auto& threads = compute.m_attributes->at(Name{ "numthreads" });
        ASSERT_EQ(3, threads.size());
        EXPECT_EQ(1, AZStd::any_cast<int>(threads.front()));
        ASSERT_TRUE(entries.at("GS").m_attributes);
        EXPECT_TRUE(entries.at("GS").m_attributes->contains(Name{ "maxvertexcount" }));
        EXPECT_FALSE(entries.at("Nested").m_attributes);
    }

    TEST_F(ShaderBuilderUtilityTests, RayLibraryKeepsDeclaredStageWhenTheExportNameDiffers)
    {
        rapidjson::Document input;
        input.Parse(R"({ "inputLayouts": [{ "entry": "ObbIntersection", "streams": [] }] })");
        ShaderBuilder::AzslCompiler compiler("test.azsl", ".");
        RPI::ShaderSourceData::ProgramSettings program;
        program.m_entryPoints = { { "Intersection", RPI::ShaderStageType::RayTracing } };
        ShaderBuilder::ShaderEntryPoints entries;
        ASSERT_TRUE(compiler.ParseEntryPoints(input, program, entries));
        ASSERT_EQ(1, entries.size());
        EXPECT_EQ(RPI::ShaderStageType::RayTracing, entries.at("Intersection").m_type);
        EXPECT_FALSE(entries.at("Intersection").m_attributes);
    }

    TEST_F(ShaderBuilderUtilityTests, IncludedFilesParser_ParseStringAndGetIncludedFiles)
    {
        AZStd::string haystack(
            R"(
                Some content to parse
                #include <valid_file1.azsli>
                // #include <valid_file2.azsli>
                blah # include "valid_file3.azsli"
                bar include <a\dire-ctory\invalid-file4.azsli>
                foo #   include "a/directory/valid-file5.azsli"
                # include <a\dire-ctory\valid-file6.azsli>
                #includ "a\dire-ctory\invalid-file7.azsli"
                #include <..\Relative\Path\To\File.azsi>
                #include <C:\Absolute\Path\To\File.azsi>
            )"
        );

        AZ::ShaderBuilder::ShaderBuilderUtility::IncludedFilesParser includedFilesParser;
        auto fileList = includedFilesParser.ParseStringAndGetIncludedFiles(haystack);
        EXPECT_EQ(fileList.size(), 7);

        ExpectHasIncludeFile(fileList, true, "valid_file1.azsli");
        ExpectHasIncludeFile(fileList, true, "valid_file2.azsli");
        ExpectHasIncludeFile(fileList, true, "valid_file3.azsli");
        ExpectHasIncludeFile(fileList, false, "a\\dire-ctory\\invalid-file4.azsli");
        ExpectHasIncludeFile(fileList, true, "a\\directory\\valid-file5.azsli");
        ExpectHasIncludeFile(fileList, true, "a\\dire-ctory\\valid-file6.azsli");
        ExpectHasIncludeFile(fileList, false, "a\\dire-ctory\\invalid-file7.azsli");
        ExpectHasIncludeFile(fileList, true, "C:\\Absolute\\Path\\To\\File.azsi");
        ExpectHasIncludeFile(fileList, true, "..\\Relative\\Path\\To\\File.azsi");
    }

    TEST_F(ShaderBuilderUtilityTests, IncludedFilesParser_HandlesMaterialPipelineMacros)
    {
        AZStd::string haystack(
            R"(
                #define MATERIAL_TYPE_AZSLI_FILE_PATH "D:\o3de\Gems\Atom\TestData\TestData\Materials\Types\MaterialPipelineTest_Animated.azsli" 
                #define MATERIAL_PARAMETERS_AZSLI_FILE_PATH "D:\project assets\Generated\MaterialParameters.azsli"
                #define MATERIAL_TYPE_AZSLI_FILE_PATH_SUFFIX "D:\project\NotAnInclude.azsli"
                #define UNRELATED_FILE_PATH "D:\project\AlsoNotAnInclude.azsli"
                #include "D:\o3de\Gems\Atom\Feature\Common\Assets\Materials\Pipelines\LowEndPipeline\ForwardPass_BaseLighting.azsli" 
            )"
        );

        AZ::ShaderBuilder::ShaderBuilderUtility::IncludedFilesParser includedFilesParser;
        auto fileList = includedFilesParser.ParseStringAndGetIncludedFiles(haystack);
        EXPECT_EQ(fileList.size(), 3);

        ExpectHasIncludeFile(fileList, true, R"(D:\o3de\Gems\Atom\TestData\TestData\Materials\Types\MaterialPipelineTest_Animated.azsli)");
        ExpectHasIncludeFile(fileList, true, R"(D:\project assets\Generated\MaterialParameters.azsli)");
        ExpectHasIncludeFile(fileList, true, R"(D:\o3de\Gems\Atom\Feature\Common\Assets\Materials\Pipelines\LowEndPipeline\ForwardPass_BaseLighting.azsli)");
        ExpectHasIncludeFile(fileList, false, R"(D:\project\NotAnInclude.azsli)");
        ExpectHasIncludeFile(fileList, false, R"(D:\project\AlsoNotAnInclude.azsli)");
    }

} //namespace UnitTest

//AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);
