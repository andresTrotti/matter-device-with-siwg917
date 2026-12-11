/*
 *
 *    Copyright (c) 2022 Project CHIP Authors
 *
 *    Licensed under the Apache License, Version 2.0 (the "License");
 *    you may not use this file except in compliance with the License.
 *    You may obtain a copy of the License at
 *
 *        http://www.apache.org/licenses/LICENSE-2.0
 *
 *    Unless required by applicable law or agreed to in writing, software
 *    distributed under the License is distributed on an "AS IS" BASIS,
 *    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *    See the License for the specific language governing permissions and
 *    limitations under the License.
 */


// DO NOT EDIT - Generated file
//
// Application configuration for ScenesManagement based on EMBER configuration
#pragma once

#include <app/util/cluster-config.h>
#include <clusters/ScenesManagement/AttributeIds.h>
#include <clusters/ScenesManagement/CommandIds.h>
#include <clusters/ScenesManagement/Enums.h>

#include <array>

namespace chip {
namespace app {
namespace Clusters {
namespace ScenesManagement {
namespace StaticApplicationConfig {
namespace detail {
inline constexpr AttributeId kEndpoint5EnabledAttributes[] = {
    Attributes::SceneTableSize::Id,
    Attributes::FabricSceneInfo::Id,
    Attributes::GeneratedCommandList::Id,
    Attributes::AcceptedCommandList::Id,
    Attributes::AttributeList::Id,
    Attributes::FeatureMap::Id,
    Attributes::ClusterRevision::Id,
};
inline constexpr CommandId kEndpoint5EnabledCommands[] = {
    Commands::AddScene::Id,
    Commands::ViewScene::Id,
    Commands::RemoveScene::Id,
    Commands::RemoveAllScenes::Id,
    Commands::StoreScene::Id,
    Commands::RecallScene::Id,
    Commands::GetSceneMembership::Id,
    Commands::CopyScene::Id,
};
} // namespace detail

using FeatureBitmapType = Feature;

inline constexpr std::array<Clusters::StaticApplicationConfig::ClusterConfiguration<FeatureBitmapType>, 1 + 0> kFixedClusterConfig = { {
    {
        .endpointNumber = 5,
        .featureMap = BitFlags<FeatureBitmapType> {
        },
        .enabledAttributes =
            Span<const AttributeId>(detail::kEndpoint5EnabledAttributes),
        .enabledCommands =
            Span<const CommandId>(detail::kEndpoint5EnabledCommands),
    },
} };

// If a specific attribute is supported at all across all endpoint static instantiations
inline constexpr bool IsAttributeEnabledOnSomeEndpoint(AttributeId attributeId) {
  switch (attributeId) {
    case Attributes::SceneTableSize::Id:
      return true;
    case Attributes::FabricSceneInfo::Id:
      return true;
    case Attributes::GeneratedCommandList::Id:
      return true;
    case Attributes::AcceptedCommandList::Id:
      return true;
    case Attributes::AttributeList::Id:
      return true;
    case Attributes::FeatureMap::Id:
      return true;
    case Attributes::ClusterRevision::Id:
      return true;
    default:
      return false;
  }
}

// If a specific command is supported at all across all endpoint static instantiations
inline constexpr bool IsCommandEnabledOnSomeEndpoint(CommandId commandId) {
  switch (commandId) {
    case Commands::AddScene::Id:
      return true;
    case Commands::ViewScene::Id:
      return true;
    case Commands::RemoveScene::Id:
      return true;
    case Commands::RemoveAllScenes::Id:
      return true;
    case Commands::StoreScene::Id:
      return true;
    case Commands::RecallScene::Id:
      return true;
    case Commands::GetSceneMembership::Id:
      return true;
    case Commands::CopyScene::Id:
      return true;
    default:
      return false;
  }
}

} // namespace StaticApplicationConfig
} // namespace ScenesManagement
} // namespace Clusters
} // namespace app
} // namespace chip