#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(FILES
    Include/OpenXR/InputDeviceXRController.h
    Include/OpenXR/OpenXRUtils.h
    Include/OpenXR/OpenXRInteractionProfilesAsset.h
    Include/OpenXR/OpenXRActionSetsAsset.h
    Include/OpenXR/OpenXRAssetsValidator.h
    Include/OpenXR/OpenXRActionsInterface.h
    Include/OpenXR/OpenXRReferenceSpacesInterface.h
    Source/InputDeviceXRController.cpp
    Source/OpenXRSystemComponent.cpp
    Source/OpenXRUtils.cpp
    Source/XRCameraMovementComponent.cpp
    Source/XRCameraMovementComponent.h
    Source/OpenXRInteractionProfilesAsset.cpp
    Source/OpenXRActionSetsAsset.cpp
    Source/OpenXRAssetsValidator.cpp
    Source/OpenXRReferenceSpacesManager.cpp
    Source/OpenXRReferenceSpacesManager.h
    Source/OpenXRActionsManager.cpp
    Source/OpenXRActionsManager.h
    Source/OpenXRBehaviorReflection.cpp
    Source/OpenXRBehaviorReflection.h
    Source/XRRayInteractorComponent.h
    Source/XRRayInteractorComponent.cpp
    Source/XRInteractableComponent.h
    Source/XRInteractableComponent.cpp
    Source/OpenXRSystemComponent.h
    Source/Devices/Common/Default/InputDeviceXRController_Default.cpp
    Source/Devices/Common/Default/OculusTouch_Default.cpp
    Source/Devices/Common/Default/OculusTouch_Default.h
    Source/Devices/Common/XRControllerComponent.cpp
    Source/Devices/Common/XRControllerComponent.h
    Source/Devices/Common/XRControllerAnimationsComponent.cpp
    Source/Devices/Common/XRControllerAnimationsComponent.h
    Source/Devices/Common/XRControllersConfig.cpp
    Source/Devices/Common/XRControllersConfig.h
)
