// MIT License
//
// Copyright(c) 2022-2024 Matthieu Bucchianeri
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this softwareand associated documentation files(the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and /or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions :
//
// The above copyright noticeand this permission notice shall be included in all
// copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include "pch.h"

#include "log.h"
#include "runtime.h"
#include "utils.h"

namespace {
    std::string rreplace(const std::string& str, const std::string& from, const std::string& to) {
        std::string copy(str);
        const size_t start_pos = str.rfind(from);
        copy.replace(start_pos, from.length(), to);

        return copy;
    }
} // namespace

namespace virtualdesktop_openxr {

    using namespace virtualdesktop_openxr::log;
    using namespace virtualdesktop_openxr::utils;

    void OpenXrRuntime::initializeRemappingTables() {
        // 1:1 mappings.
        m_controllerMappingTable.insert_or_assign(std::make_pair("/interaction_profiles/oculus/touch_controller",
                                                                 "/interaction_profiles/oculus/touch_controller"),
                                                  [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                                                      return mapPathToTouchControllerInputState(
                                                          xrAction, getXrPath(binding), source);
                                                  });
        if (has_XR_VALVE_frame_controller_interaction) {
            m_controllerMappingTable.insert_or_assign(
                std::make_pair("/interaction_profiles/valve/frame_controller_valve",
                               "/interaction_profiles/valve/frame_controller_valve"),
                [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                    return mapPathToFrameControllerInputState(xrAction, getXrPath(binding), source);
                });
        }

        // Virtual mappings to Touch controller.
        if (has_XR_VALVE_frame_controller_interaction) {
            m_controllerMappingTable.insert_or_assign(
                std::make_pair("/interaction_profiles/valve/frame_controller_valve",
                               "/interaction_profiles/oculus/touch_controller"),
                [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                    const auto remapped = remapFrameControllerToTouchController(getXrPath(binding));
                    if (remapped.has_value()) {
                        return mapPathToTouchControllerInputState(xrAction, remapped.value(), source);
                    }
                    return false;
                });
        }
        m_controllerMappingTable.insert_or_assign(
            std::make_pair("/interaction_profiles/valve/index_controller",
                           "/interaction_profiles/oculus/touch_controller"),
            [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                const auto remapped = remapIndexControllerToTouchController(getXrPath(binding));
                if (remapped.has_value()) {
                    return mapPathToTouchControllerInputState(xrAction, remapped.value(), source);
                }
                return false;
            });
        m_controllerMappingTable.insert_or_assign(
            std::make_pair("/interaction_profiles/htc/vive_controller",
                           "/interaction_profiles/oculus/touch_controller"),
            [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                const auto remapped = remapViveControllerToTouchController(getXrPath(binding));
                if (remapped.has_value()) {
                    return mapPathToTouchControllerInputState(xrAction, remapped.value(), source);
                }
                return false;
            });
        m_controllerMappingTable.insert_or_assign(
            std::make_pair("/interaction_profiles/microsoft/motion_controller",
                           "/interaction_profiles/oculus/touch_controller"),
            [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                const auto remapped = remapMicrosoftMotionControllerToTouchController(getXrPath(binding));
                if (remapped.has_value()) {
                    return mapPathToTouchControllerInputState(xrAction, remapped.value(), source);
                }
                return false;
            });
        m_controllerMappingTable.insert_or_assign(
            std::make_pair("/interaction_profiles/khr/simple_controller",
                           "/interaction_profiles/oculus/touch_controller"),
            [&](const Action& xrAction, XrPath binding, ActionSource& source) {
                const auto remapped = remapSimpleControllerToTouchController(getXrPath(binding));
                if (remapped.has_value()) {
                    return mapPathToTouchControllerInputState(xrAction, remapped.value(), source);
                }
                return false;
            });

        // Functions for validating paths.
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/oculus/touch_controller",
            [&](const std::string& path) { return getTouchControllerLocalizedSourceName(path) != "<Unknown>"; });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/khr/simple_controller", [&](const std::string& path) {
                if (endsWith(path, "/input/select/click") || endsWith(path, "/input/select") ||
                    endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                    endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                    endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                    endsWith(path, "/output/haptic") ||
                    (has_XR_EXT_palm_pose &&
                     (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                    ((has_XR_KHR_maintenance1 || (has_XR_KHR_maintenance1 || m_apiMinor >= 1)) &&
                     (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                    return true;
                }
                return false;
            });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/htc/vive_controller", [&](const std::string& path) {
                if (endsWith(path, "/input/system/click") || endsWith(path, "/input/system") ||
                    endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/force") ||
                    endsWith(path, "/input/squeeze") || endsWith(path, "/input/menu/click") ||
                    endsWith(path, "/input/menu") || endsWith(path, "/input/trigger/click") ||
                    endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger") ||
                    endsWith(path, "/input/trackpad") || endsWith(path, "/input/trackpad/x") ||
                    endsWith(path, "/input/trackpad/y") || endsWith(path, "/input/trackpad/click") ||
                    endsWith(path, "/input/trackpad/force") || endsWith(path, "/input/trackpad") ||
                    endsWith(path, "/input/trackpad/touch") || endsWith(path, "/input/grip/pose") ||
                    endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                    endsWith(path, "/output/haptic") ||
                    (has_XR_EXT_palm_pose &&
                     (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                    ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                     (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                    return true;
                }
                return false;
            });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/valve/index_controller", [&](const std::string& path) {
                if (endsWith(path, "/input/system/click") || endsWith(path, "/input/system") ||
                    endsWith(path, "/input/system/touch") || endsWith(path, "/input/a/click") ||
                    endsWith(path, "/input/a") || endsWith(path, "/input/a/touch") ||
                    endsWith(path, "/input/b/click") || endsWith(path, "/input/b") ||
                    endsWith(path, "/input/b/touch") || endsWith(path, "/input/squeeze/click") ||
                    endsWith(path, "/input/squeeze/value") || endsWith(path, "/input/squeeze") ||
                    endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/trigger/click") ||
                    endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger") ||
                    endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/thumbstick") ||
                    endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                    endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick") ||
                    endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/trackpad") ||
                    endsWith(path, "/input/trackpad/x") || endsWith(path, "/input/trackpad/y") ||
                    endsWith(path, "/input/trackpad/force") || endsWith(path, "/input/trackpad/touch") ||
                    endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                    endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                    endsWith(path, "/output/haptic") ||
                    (has_XR_EXT_palm_pose &&
                     (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                    ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                     (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                    return true;
                }
                return false;
            });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/microsoft/motion_controller", [&](const std::string& path) {
                if (endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                    endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                    endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                    endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                    endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick") ||
                    endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                    endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/force") ||
                    endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/trackpad") ||
                    endsWith(path, "/input/trackpad/x") || endsWith(path, "/input/trackpad/y") ||
                    endsWith(path, "/input/trackpad/click") || endsWith(path, "/input/trackpad/force") ||
                    endsWith(path, "/input/trackpad/touch") || endsWith(path, "/input/grip/pose") ||
                    endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                    endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                    (has_XR_EXT_palm_pose &&
                     (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                    ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                     (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                    return true;
                }
                return false;
            });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/google/daydream_controller", [&](const std::string& path) {
                if (endsWith(path, "/input/select/click") || endsWith(path, "/input/select") ||
                    endsWith(path, "/input/trackpad") || endsWith(path, "/input/trackpad/x") ||
                    endsWith(path, "/input/trackpad/y") || endsWith(path, "/input/trackpad/click") ||
                    endsWith(path, "/input/trackpad/force") || endsWith(path, "/input/trackpad/touch") ||
                    endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                    endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                    (has_XR_EXT_palm_pose &&
                     (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                    ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                     (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                    return true;
                }
                return false;
            });
        m_controllerValidPathsTable.insert_or_assign("/interaction_profiles/htc/vive_pro", [](const std::string& path) {
            if (path == "/user/head/input/system/click" || path == "/user/head/input/system" ||
                path == "/user/head/input/volume_up/click" || path == "/user/head/input/volume_up" ||
                path == "/user/head/input/volume_down/click" || path == "/user/head/input/volume_down" ||
                path == "/user/head/input/mute_mic/click" || path == "/user/head/input/mute_mic") {
                return true;
            }
            return false;
        });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/microsoft/xbox_controller", [](const std::string& path) {
                if (path == "/user/gamepad/input/menu/click" || path == "/user/gamepad/input/menu" ||
                    path == "/user/gamepad/input/view/click" || path == "/user/gamepad/input/view" ||
                    path == "/user/gamepad/input/a/click" || path == "/user/gamepad/input/a" ||
                    path == "/user/gamepad/input/b/click" || path == "/user/gamepad/input/b" ||
                    path == "/user/gamepad/input/x/click" || path == "/user/gamepad/input/x" ||
                    path == "/user/gamepad/input/y/click" || path == "/user/gamepad/input/y" ||
                    path == "/user/gamepad/input/dpad_down/click" || path == "/user/gamepad/input/dpad_down" ||
                    path == "/user/gamepad/input/dpad_right/click" || path == "/user/gamepad/input/dpad_right" ||
                    path == "/user/gamepad/input/dpad_up/click" || path == "/user/gamepad/input/dpad_up" ||
                    path == "/user/gamepad/input/dpad_left/click" || path == "/user/gamepad/input/dpad_left" ||
                    path == "/user/gamepad/input/shoulder_left/click" || path == "/user/gamepad/input/shoulder_left" ||
                    path == "/user/gamepad/input/shoulder_right/click" ||
                    path == "/user/gamepad/input/shoulder_right" || path == "/user/gamepad/input/trigger_left/click" ||
                    path == "/user/gamepad/input/trigger_left/value" ||
                    path == "/user/gamepad/input/trigger_left/force" || path == "/user/gamepad/input/trigger_left" ||
                    path == "/user/gamepad/input/trigger_right/click" ||
                    path == "/user/gamepad/input/trigger_right/value" ||
                    path == "/user/gamepad/input/trigger_right/force" || path == "/user/gamepad/input/trigger_right" ||
                    path == "/user/gamepad/input/thumbstick_left" || path == "/user/gamepad/input/thumbstick_left/x" ||
                    path == "/user/gamepad/input/thumbstick_left/y" ||
                    path == "/user/gamepad/input/thumbstick_left/click" ||
                    path == "/user/gamepad/input/thumbstick_left/force" ||
                    path == "/user/gamepad/input/thumbstick_right" ||
                    path == "/user/gamepad/input/thumbstick_right/x" ||
                    path == "/user/gamepad/input/thumbstick_right/y" ||
                    path == "/user/gamepad/input/thumbstick_right/click" ||
                    path == "/user/gamepad/input/thumbstick_right/force" ||
                    path == "/user/gamepad/output/haptic_left" || path == "/user/gamepad/output/haptic_right" ||
                    path == "/user/gamepad/output/haptic_left_trigger" ||
                    path == "/user/gamepad/output/haptic_right_trigger") {
                    return true;
                }
                return false;
            });
        m_controllerValidPathsTable.insert_or_assign(
            "/interaction_profiles/oculus/go_controller", [&](const std::string& path) {
                if (endsWith(path, "/input/system/click") || endsWith(path, "/input/system") ||
                    endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger") ||
                    endsWith(path, "/input/back/click") || endsWith(path, "/input/back") ||
                    endsWith(path, "/input/trackpad") || endsWith(path, "/input/trackpad/x") ||
                    endsWith(path, "/input/trackpad/y") || endsWith(path, "/input/trackpad/click") ||
                    endsWith(path, "/input/trackpad/force") || endsWith(path, "/input/trackpad/touch") ||
                    endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                    endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                    (has_XR_EXT_palm_pose &&
                     (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                    ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                     (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                    return true;
                }
                return false;
            });
        if (m_apiMinor >= 1) {
            // OpenXR 1.1 brings in a bunch of interaction profiles into core spec:
            // https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XR_KHR_maintenance1
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/hp/mixed_reality_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x" ||
                        path == "/user/hand/left/input/y/click" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/left/right/a" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick") ||
                        endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                        endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/force") ||
                        endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/grip/pose") ||
                        endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                        endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/samsung/odyssey_controller", [&](const std::string& path) {
                    if (endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick") ||
                        endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                        endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/force") ||
                        endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/trackpad") ||
                        endsWith(path, "/input/trackpad/x") || endsWith(path, "/input/trackpad/y") ||
                        endsWith(path, "/input/trackpad/click") || endsWith(path, "/input/trackpad/force") ||
                        endsWith(path, "/input/trackpad/touch") || endsWith(path, "/input/grip/pose") ||
                        endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                        endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/samsung/odyssey_controller", [&](const std::string& path) {
                    if (endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick") ||
                        endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                        endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/force") ||
                        endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/trackpad") ||
                        endsWith(path, "/input/trackpad/x") || endsWith(path, "/input/trackpad/y") ||
                        endsWith(path, "/input/trackpad/click") || endsWith(path, "/input/trackpad/force") ||
                        endsWith(path, "/input/trackpad/touch") || endsWith(path, "/input/grip/pose") ||
                        endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                        endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/bytedance/pico_neo3_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                        endsWith(path, "/input/system/click") || endsWith(path, "/input/system") ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/bytedance/pico4_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        endsWith(path, "/input/system/click") || endsWith(path, "/input/system") ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/bytedance/pico_g3_controller", [&](const std::string& path) {
                    if (endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick") ||
                        endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                        endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/force") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/meta/touch_pro_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/thumbrest/touch") || endsWith(path, "/input/thumbrest/force") ||
                        endsWith(path, "/input/thumbrest") || endsWith(path, "/input/stylus/force") ||
                        endsWith(path, "/input/stylus") || endsWith(path, "/input/trigger_curl/value") ||
                        endsWith(path, "/input/trigger_curl") || endsWith(path, "/input/trigger_slide/value") ||
                        endsWith(path, "/input/trigger_slide") || endsWith(path, "/input/trigger/proximity") ||
                        endsWith(path, "/input/thumb_resting_surfaces/proximity") ||
                        endsWith(path, "/input/thumb_resting_surfaces") || endsWith(path, "/input/grip/pose") ||
                        endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                        endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                        endsWith(path, "/output/haptic_trigger") || endsWith(path, "/output/haptic_thumb") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/htc/vive_cosmos_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x" ||
                        path == "/user/hand/left/input/y/click" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/left/right/a" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/shoulder/click") ||
                        endsWith(path, "/input/shoulder") || endsWith(path, "/input/thumbstick") ||
                        endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                        endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/grip/pose") ||
                        endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                        endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/htc/vive_focus3_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x" ||
                        path == "/user/hand/left/input/y/click" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/left/right/a" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/touch") ||
                        endsWith(path, "/input/squeeze/value") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/touch") ||
                        endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/shoulder/click") || endsWith(path, "/input/shoulder") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/thumbrest/touch") || endsWith(path, "/input/thumbrest/force") ||
                        endsWith(path, "/input/thumbrest") || endsWith(path, "/input/grip/pose") ||
                        endsWith(path, "/input/grip") || endsWith(path, "/input/aim/pose") ||
                        endsWith(path, "/input/aim") || endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/meta/touch_plus_controller", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger/force") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick") ||
                        endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                        endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/force") ||
                        endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/thumbrest/touch") ||
                        endsWith(path, "/input/thumbrest/force") || endsWith(path, "/input/thumbrest") ||
                        endsWith(path, "/input/thumb_resting_surfaces/proximity") ||
                        endsWith(path, "/input/thumb_resting_surfaces") || endsWith(path, "/input/trigger/proximity") ||
                        endsWith(path, "/input/trigger_curl/value") || endsWith(path, "/input/trigger_curl") ||
                        endsWith(path, "/input/trigger_slide/value") || endsWith(path, "/input/trigger_slide") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") || endsWith(path, "/output/haptic_trigger") ||
                        endsWith(path, "/output/haptic_thumb") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            // https://registry.khronos.org/OpenXR/specs/1.1/html/xrspec.html#XR_ML_ml2_controller_interaction
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/ml/ml2_controller", [&](const std::string& path) {
                    if (endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu") ||
                        endsWith(path, "/input/home/click") || endsWith(path, "/input/home") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger") || endsWith(path, "/input/trackpad") ||
                        endsWith(path, "/input/trackpad/x") || endsWith(path, "/input/trackpad/y") ||
                        endsWith(path, "/input/trackpad/click") || endsWith(path, "/input/trackpad/force") ||
                        endsWith(path, "/input/trackpad") || endsWith(path, "/input/trackpad/touch") ||
                        endsWith(path, "/input/shoulder/click") || endsWith(path, "/input/shoulder") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/meta/touch_controller_rift_cv1", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/thumbrest/touch") || endsWith(path, "/input/thumbrest/force") ||
                        endsWith(path, "/input/thumbrest") ||
                        endsWith(path, "/input/thumb_resting_surfaces/proximity") ||
                        endsWith(path, "/input/thumb_resting_surfaces") || endsWith(path, "/input/trigger/proximity") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/meta/touch_controller_quest_1_rift_s", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/thumb_resting_surfaces/proximity") ||
                        endsWith(path, "/input/thumb_resting_surfaces") || endsWith(path, "/input/trigger/proximity") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/meta/touch_controller_quest_2", [&](const std::string& path) {
                    if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x/touch" ||
                        path == "/user/hand/left/input/x" || path == "/user/hand/left/input/y/click" ||
                        path == "/user/hand/left/input/y/touch" || path == "/user/hand/left/input/y" ||
                        path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                        path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                        path == "/user/hand/left/right/a" || path == "/user/hand/right/input/b/touch" ||
                        path == "/user/hand/right/input/b/click" || path == "/user/hand/left/right/b" ||
                        path == "/user/hand/right/input/system/click" || path == "/user/hand/left/right/system" ||
                        endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                        endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                        endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                        endsWith(path, "/input/trigger/touch") || endsWith(path, "/input/trigger") ||
                        endsWith(path, "/input/thumbstick") || endsWith(path, "/input/thumbstick/x") ||
                        endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                        endsWith(path, "/input/thumbstick/force") || endsWith(path, "/input/thumbstick/touch") ||
                        endsWith(path, "/input/thumbrest/touch") || endsWith(path, "/input/thumbrest") ||
                        endsWith(path, "/input/thumb_resting_surfaces/proximity") ||
                        endsWith(path, "/input/thumb_resting_surfaces") || endsWith(path, "/input/trigger/proximity") ||
                        endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                        endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                        endsWith(path, "/output/haptic") ||
                        (has_XR_EXT_palm_pose &&
                         (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) ||
                        ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                         (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")))) {
                        return true;
                    }
                    return false;
                });
        }
        if (has_XR_HTCX_vive_tracker_interaction) {
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/htc/vive_tracker_htcx",
                [&](const std::string& path) { return getViveTrackerLocalizedSourceName(path) != "<Unknown>"; });
        }
        if (has_XR_VALVE_frame_controller_interaction) {
            m_controllerValidPathsTable.insert_or_assign(
                "/interaction_profiles/valve/frame_controller_valve",
                [&](const std::string& path) { return getFrameControllerLocalizedSourceName(path) != "<Unknown>"; });
        }
    }

    bool OpenXrRuntime::mapPathToTouchControllerInputState(const Action& xrAction,
                                                           const std::string& path,
                                                           ActionSource& source) const {
        source.buttonMap = nullptr;
        source.floatValue = nullptr;
        source.vector2fValue = nullptr;

        if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_X;
            source.sourceIndex = ActionSourceIndex::X;
        } else if (path == "/user/hand/left/input/x/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_X;
            source.sourceIndex = ActionSourceIndex::XTouch;
        } else if (path == "/user/hand/left/input/y/click" || path == "/user/hand/left/input/y") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Y;
            source.sourceIndex = ActionSourceIndex::Y;
        } else if (path == "/user/hand/left/input/y/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_Y;
            source.sourceIndex = ActionSourceIndex::YTouch;
        } else if (path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/menu") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Enter;
            source.sourceIndex = ActionSourceIndex::Menu;
        } else if (path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_A;
            source.sourceIndex = ActionSourceIndex::A;
        } else if (path == "/user/hand/right/input/a/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_A;
            source.sourceIndex = ActionSourceIndex::ATouch;
        } else if (path == "/user/hand/right/input/b/click" || path == "/user/hand/right/input/b") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_B;
            source.sourceIndex = ActionSourceIndex::B;
        } else if (path == "/user/hand/right/input/b/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_B;
            source.sourceIndex = ActionSourceIndex::BTouch;
        } else if (path == "/user/hand/right/input/system/click" || path == "/user/hand/right/input/system") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Home;
        } else if (endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                   endsWith(path, "/input/squeeze")) {
            source.floatValue = m_cachedInputState.HandTrigger;
            source.sourceIndex = ActionSourceIndex::Squeeze;
        } else if (endsWith(path, "/input/squeeze/force")) {
            source.floatValue = m_cachedInputState.HandTrigger;
            source.sourceIndex = ActionSourceIndex::Squeeze;
        } else if (endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                   endsWith(path, "/input/trigger")) {
            source.floatValue = m_cachedInputState.IndexTrigger;
            source.sourceIndex = ActionSourceIndex::Trigger;
        } else if (path == "/user/hand/left/input/trigger/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_LIndexTrigger;
            source.sourceIndex = ActionSourceIndex::TriggerTouch;
        } else if (path == "/user/hand/right/input/trigger/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_RIndexTrigger;
            source.sourceIndex = ActionSourceIndex::TriggerTouch;
        } else if (path == "/user/hand/left/input/thumbstick/click" ||
                   (xrAction.type == XR_ACTION_TYPE_BOOLEAN_INPUT && path == "/user/hand/left/input/thumbstick")) {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_LThumb;
            source.sourceIndex = ActionSourceIndex::Thumbstick;
        } else if (path == "/user/hand/right/input/thumbstick/click" ||
                   (xrAction.type == XR_ACTION_TYPE_BOOLEAN_INPUT && path == "/user/hand/right/input/thumbstick")) {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_RThumb;
            source.sourceIndex = ActionSourceIndex::Thumbstick;
        } else if (endsWith(path, "/input/thumbstick")) {
            source.vector2fValue = m_cachedInputState.ThumbstickNoDeadzone;
            source.vector2fIndex = -1;
            source.sourceIndex = ActionSourceIndex::ThumbstickXY;
        } else if (endsWith(path, "/input/thumbstick/x")) {
            source.vector2fValue = m_cachedInputState.ThumbstickNoDeadzone;
            source.vector2fIndex = 0;
            source.sourceIndex = ActionSourceIndex::ThumbstickX;
        } else if (endsWith(path, "/input/thumbstick/y")) {
            source.vector2fValue = m_cachedInputState.ThumbstickNoDeadzone;
            source.vector2fIndex = 1;
            source.sourceIndex = ActionSourceIndex::ThumbstickY;
        } else if (path == "/user/hand/left/input/thumbstick/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_LThumb;
            source.sourceIndex = ActionSourceIndex::ThumbstickTouch;
        } else if (path == "/user/hand/right/input/thumbstick/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_RThumb;
            source.sourceIndex = ActionSourceIndex::ThumbstickTouch;
        } else if (path == "/user/hand/left/input/thumbrest/touch" || path == "/user/hand/left/input/thumbrest") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_LThumbRest;
            source.sourceIndex = ActionSourceIndex::ThumbrestTouch;
        } else if (path == "/user/hand/right/input/thumbrest/touch" || path == "/user/hand/right/input/thumbrest") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_RThumbRest;
            source.sourceIndex = ActionSourceIndex::ThumbrestTouch;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip")) {
            source.sourceIndex = ActionSourceIndex::Grip;
        } else if (endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim")) {
            source.sourceIndex = ActionSourceIndex::Aim;
        } else if (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")) {
            source.sourceIndex = ActionSourceIndex::Palm;
        } else if (endsWith(path, "/output/haptic")) {
            // Do nothing.
        } else {
            // No possible binding.
            return false;
        }

        source.realPath = path;

        return true;
    }

    // https://partner.steamgames.com/doc/steamhardware/steamframe/input
    // Right controller: A/B/X/Y, Menu, System, Bumper. Left controller: D-Pad, View, System, Bumper.
    bool OpenXrRuntime::mapPathToFrameControllerInputState(const Action& xrAction,
                                                           const std::string& path,
                                                           ActionSource& source) const {
        source.buttonMap = nullptr;
        source.floatValue = nullptr;
        source.vector2fValue = nullptr;

        if (path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_A;
            source.sourceIndex = ActionSourceIndex::A;
        } else if (path == "/user/hand/right/input/a/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_A;
            source.sourceIndex = ActionSourceIndex::ATouch;
        } else if (path == "/user/hand/right/input/b/click" || path == "/user/hand/right/input/b") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_B;
            source.sourceIndex = ActionSourceIndex::B;
        } else if (path == "/user/hand/right/input/b/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_B;
            source.sourceIndex = ActionSourceIndex::BTouch;
        } else if (path == "/user/hand/right/input/x/click" || path == "/user/hand/right/input/x") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_X;
            source.sourceIndex = ActionSourceIndex::X;
        } else if (path == "/user/hand/right/input/x/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_X;
            source.sourceIndex = ActionSourceIndex::XTouch;
        } else if (path == "/user/hand/right/input/y/click" || path == "/user/hand/right/input/y") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Y;
            source.sourceIndex = ActionSourceIndex::Y;
        } else if (path == "/user/hand/right/input/y/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_Y;
            source.sourceIndex = ActionSourceIndex::YTouch;
        } else if (path == "/user/hand/right/input/menu/click" || path == "/user/hand/right/input/menu") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Enter;
            source.sourceIndex = ActionSourceIndex::Menu;
        } else if (path == "/user/hand/left/input/view/click" || path == "/user/hand/left/input/view") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Back;
            source.sourceIndex = ActionSourceIndex::View;
        } else if (path == "/user/hand/left/input/dpad_up/click" || path == "/user/hand/left/input/dpad_up") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Up;
            source.sourceIndex = ActionSourceIndex::DPadUp;
        } else if (path == "/user/hand/left/input/dpad_down/click" || path == "/user/hand/left/input/dpad_down") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Down;
            source.sourceIndex = ActionSourceIndex::DPadDown;
        } else if (path == "/user/hand/left/input/dpad_left/click" || path == "/user/hand/left/input/dpad_left") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Left;
            source.sourceIndex = ActionSourceIndex::DPadLeft;
        } else if (path == "/user/hand/left/input/dpad_right/click" || path == "/user/hand/left/input/dpad_right") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Right;
            source.sourceIndex = ActionSourceIndex::DPadRight;
#if 0 // Not until Virtual Desktop 1.35.x.
        } else if (path == "/user/hand/left/input/dpad_up/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_Up;
            source.sourceIndex = ActionSourceIndex::DPadUpTouch;
        } else if (path == "/user/hand/left/input/dpad_down/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_Down;
            source.sourceIndex = ActionSourceIndex::DPadDownTouch;
        } else if (path == "/user/hand/left/input/dpad_left/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_Left;
            source.sourceIndex = ActionSourceIndex::DPadLeftTouch;
        } else if (path == "/user/hand/left/input/dpad_right/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_Right;
            source.sourceIndex = ActionSourceIndex::DPadRightTouch;
#endif
        } else if (path == "/user/hand/right/input/system/click" || path == "/user/hand/right/input/system") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_Home;
        } else if (path == "/user/hand/left/input/bumper/click" || path == "/user/hand/left/input/bumper") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_LShoulder;
            source.sourceIndex = ActionSourceIndex::Bumper;
        } else if (path == "/user/hand/left/input/bumper/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_LShoulder;
            source.sourceIndex = ActionSourceIndex::BumperTouch;
        } else if (path == "/user/hand/right/input/bumper/click" || path == "/user/hand/right/input/bumper") {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_RShoulder;
            source.sourceIndex = ActionSourceIndex::Bumper;
        } else if (path == "/user/hand/right/input/bumper/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_RShoulder;
            source.sourceIndex = ActionSourceIndex::BumperTouch;
        } else if (endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                   endsWith(path, "/input/squeeze")) {
            source.floatValue = m_cachedInputState.HandTrigger;
            source.sourceIndex = ActionSourceIndex::Squeeze;
        } else if (endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                   endsWith(path, "/input/trigger")) {
            source.floatValue = m_cachedInputState.IndexTrigger;
            source.sourceIndex = ActionSourceIndex::Trigger;
        } else if (path == "/user/hand/left/input/trigger/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_LIndexTrigger;
            source.sourceIndex = ActionSourceIndex::TriggerTouch;
        } else if (path == "/user/hand/right/input/trigger/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_RIndexTrigger;
            source.sourceIndex = ActionSourceIndex::TriggerTouch;
        } else if (path == "/user/hand/left/input/thumbstick/click" ||
                   (xrAction.type == XR_ACTION_TYPE_BOOLEAN_INPUT && path == "/user/hand/left/input/thumbstick")) {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_LThumb;
            source.sourceIndex = ActionSourceIndex::Thumbstick;
        } else if (path == "/user/hand/right/input/thumbstick/click" ||
                   (xrAction.type == XR_ACTION_TYPE_BOOLEAN_INPUT && path == "/user/hand/right/input/thumbstick")) {
            source.buttonMap = &m_cachedInputState.Buttons;
            source.buttonType = ovrButton_RThumb;
            source.sourceIndex = ActionSourceIndex::Thumbstick;
        } else if (endsWith(path, "/input/thumbstick")) {
            source.vector2fValue = m_cachedInputState.ThumbstickNoDeadzone;
            source.vector2fIndex = -1;
            source.sourceIndex = ActionSourceIndex::ThumbstickXY;
        } else if (endsWith(path, "/input/thumbstick/x")) {
            source.vector2fValue = m_cachedInputState.ThumbstickNoDeadzone;
            source.vector2fIndex = 0;
            source.sourceIndex = ActionSourceIndex::ThumbstickX;
        } else if (endsWith(path, "/input/thumbstick/y")) {
            source.vector2fValue = m_cachedInputState.ThumbstickNoDeadzone;
            source.vector2fIndex = 1;
            source.sourceIndex = ActionSourceIndex::ThumbstickY;
        } else if (path == "/user/hand/left/input/thumbstick/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_LThumb;
            source.sourceIndex = ActionSourceIndex::ThumbstickTouch;
        } else if (path == "/user/hand/right/input/thumbstick/touch") {
            source.buttonMap = &m_cachedInputState.Touches;
            source.buttonType = (ovrButton)ovrTouch_RThumb;
            source.sourceIndex = ActionSourceIndex::ThumbstickTouch;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip")) {
            source.sourceIndex = ActionSourceIndex::Grip;
        } else if (endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim")) {
            source.sourceIndex = ActionSourceIndex::Aim;
        } else if (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface")) {
            source.sourceIndex = ActionSourceIndex::Palm;
        } else if (endsWith(path, "/output/haptic")) {
            // Do nothing.
        } else {
            // No possible binding.
            return false;
        }

        source.realPath = path;

        return true;
    }

    std::string OpenXrRuntime::getFrameControllerLocalizedSourceName(const std::string& path) const {
        if (path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a") {
            return "A Button";
        } else if (path == "/user/hand/right/input/a/touch") {
            return "A Touch";
        } else if (path == "/user/hand/right/input/b/click" || path == "/user/hand/right/input/b") {
            return "B Button";
        } else if (path == "/user/hand/right/input/b/touch") {
            return "B Touch";
        } else if (path == "/user/hand/right/input/x/click" || path == "/user/hand/right/input/x") {
            return "X Button";
        } else if (path == "/user/hand/right/input/x/touch") {
            return "X Touch";
        } else if (path == "/user/hand/right/input/y/click" || path == "/user/hand/right/input/y") {
            return "Y Button";
        } else if (path == "/user/hand/right/input/y/touch") {
            return "Y Touch";
        } else if (path == "/user/hand/right/input/menu/click" || path == "/user/hand/right/input/menu") {
            return "Menu Button";
        } else if (path == "/user/hand/right/input/menu/touch") {
            return "Menu Touch";
        } else if (path == "/user/hand/left/input/view/click" || path == "/user/hand/left/input/view") {
            return "View Button";
        } else if (path == "/user/hand/left/input/view/touch") {
            return "View Touch";
        } else if (path == "/user/hand/left/input/dpad_up/click" || path == "/user/hand/left/input/dpad_up") {
            return "D-Pad Up";
        } else if (path == "/user/hand/left/input/dpad_up/touch") {
            return "D-Pad Up Touch";
        } else if (path == "/user/hand/left/input/dpad_down/click" || path == "/user/hand/left/input/dpad_down") {
            return "D-Pad Down";
        } else if (path == "/user/hand/left/input/dpad_down/touch") {
            return "D-Pad Down Touch";
        } else if (path == "/user/hand/left/input/dpad_left/click" || path == "/user/hand/left/input/dpad_left") {
            return "D-Pad Left";
        } else if (path == "/user/hand/left/input/dpad_left/touch") {
            return "D-Pad Left Touch";
        } else if (path == "/user/hand/left/input/dpad_right/click" || path == "/user/hand/left/input/dpad_right") {
            return "D-Pad Right";
        } else if (path == "/user/hand/left/input/dpad_right/touch") {
            return "D-Pad Right Touch";
        } else if (endsWith(path, "/input/system/click") || endsWith(path, "/input/system")) {
            return "System Button";
        } else if (endsWith(path, "/input/system/touch")) {
            return "System Touch";
        } else if (endsWith(path, "/input/bumper/click") || endsWith(path, "/input/bumper")) {
            return "Bumper";
        } else if (endsWith(path, "/input/bumper/touch")) {
            return "Bumper Touch";
        } else if (endsWith(path, "/input/squeeze/click")) {
            return "Grip Press";
        } else if (endsWith(path, "/input/squeeze/value") || endsWith(path, "/input/squeeze")) {
            return "Grip";
        } else if (endsWith(path, "/input/squeeze/touch")) {
            return "Grip Touch";
        } else if (endsWith(path, "/input/trigger/click")) {
            return "Trigger Press";
        } else if (endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger")) {
            return "Trigger";
        } else if (endsWith(path, "/input/trigger/touch")) {
            return "Trigger Touch";
        } else if (endsWith(path, "/input/thumbstick")) {
            return "Joystick";
        } else if (endsWith(path, "/input/thumbstick/x")) {
            return "Joystick X axis";
        } else if (endsWith(path, "/input/thumbstick/y")) {
            return "Joystick Y axis";
        } else if (endsWith(path, "/input/thumbstick/click")) {
            return "Joystick Press";
        } else if (endsWith(path, "/input/thumbstick/touch")) {
            return "Joystick Touch";
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip")) {
            return "Grip Pose";
        } else if (endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim")) {
            return "Aim Pose";
        } else if (has_XR_EXT_palm_pose &&
                   (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) {
            return "Palm Pose";
        } else if ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                   (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface"))) {
            return "Grip Surface";
        } else if (endsWith(path, "/output/haptic")) {
            return "Haptics";
        }

        return "<Unknown>";
    }

    std::string OpenXrRuntime::getTouchControllerLocalizedSourceName(const std::string& path) const {
        if (path == "/user/hand/left/input/x/click" || path == "/user/hand/left/input/x") {
            return "X Button";
        } else if (path == "/user/hand/left/input/x/touch") {
            return "X Touch";
        } else if (path == "/user/hand/left/input/y/click" || path == "/user/hand/left/input/y") {
            return "Y Button";
        } else if (path == "/user/hand/left/input/y/touch") {
            return "Y Touch";
        } else if (path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu") {
            return "Menu Button";
        } else if (path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a") {
            return "A Button";
        } else if (path == "/user/hand/right/input/a/touch") {
            return "A Touch";
        } else if (path == "/user/hand/right/input/b/click" || path == "/user/hand/right/input/b") {
            return "B Button";
        } else if (path == "/user/hand/right/input/b/touch") {
            return "B Touch";
        } else if (path == "/user/hand/right/input/system/click" || path == "/user/hand/right/input/system") {
            return "System Button";
        } else if (endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                   endsWith(path, "/input/squeeze")) {
            return "Grip";
        } else if (endsWith(path, "/input/squeeze/force")) {
            return "Grip Force";
        } else if (endsWith(path, "/input/trigger/click")) {
            return "Trigger Press";
        } else if (endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger")) {
            return "Trigger";
        } else if (endsWith(path, "/input/trigger/touch")) {
            return "Trigger Touch";
        } else if (endsWith(path, "/input/thumbstick")) {
            return "Joystick";
        } else if (endsWith(path, "/input/thumbstick/x")) {
            return "Joystic X axis";
        } else if (endsWith(path, "/input/thumbstick/y")) {
            return "Joystick Y axis";
        } else if (endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick")) {
            return "Joystick Press";
        } else if (endsWith(path, "/input/thumbstick/touch")) {
            return "Joystick Touch";
        } else if (endsWith(path, "/input/thumbrest/touch") || endsWith(path, "/input/thumbrest")) {
            return "Thumbrest Touch";
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip")) {
            return "Grip Pose";
        } else if (endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim")) {
            return "Aim Pose";
        } else if (m_apiMinor >= 1 && (endsWith(path, "/input/thumb_resting_surfaces/proximity") ||
                                       endsWith(path, "/input/thumb_resting_surfaces"))) {
            return "Thumb Resting Surfaces";
        } else if (m_apiMinor >= 1 && endsWith(path, "/input/trigger/proximity")) {
            return "Trigger Proximity";
        } else if (has_XR_EXT_palm_pose &&
                   (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) {
            return "Palm Pose";
        } else if ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                   (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface"))) {
            return "Grip Surface";
        } else if (endsWith(path, "/output/haptic")) {
            return "Haptics";
        }

        return "<Unknown>";
    }

    std::string OpenXrRuntime::getViveTrackerLocalizedSourceName(const std::string& path) const {
        if (endsWith(path, "/input/system/click") || endsWith(path, "/input/system")) {
            return "System Button";
        } else if (endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/force") ||
                   endsWith(path, "/input/squeeze")) {
            return "Grip Press";
        } else if (endsWith(path, "/input/menu/click") || endsWith(path, "/input/menu")) {
            return "Menu Button";
        } else if (endsWith(path, "/input/trigger/click")) {
            return "Trigger Press";
        } else if (endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger")) {
            return "Trigger";
        } else if (endsWith(path, "/input/trackpad")) {
            return "Trackpad";
        } else if (endsWith(path, "/input/trackpad/x")) {
            return "Trackpad X axis";
        } else if (endsWith(path, "/input/trackpad/y")) {
            return "Trackpad Y axis";
        } else if (endsWith(path, "/input/trackpad/click") || endsWith(path, "/input/trackpad/force") ||
                   endsWith(path, "/input/trackpad")) {
            return "Trackpad Press";
        } else if (endsWith(path, "/input/trackpad/touch")) {
            return "Trackpad Touch";
        } else if (endsWith(path, "/input/grip/pose")) {
            return "Grip Pose";
        } else if (has_XR_EXT_palm_pose &&
                   (endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext"))) {
            return "Palm Pose";
        } else if ((has_XR_KHR_maintenance1 || m_apiMinor >= 1) &&
                   (endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface"))) {
            return "Grip Surface";
        } else if (endsWith(path, "/output/haptic")) {
            return "Haptics";
        }

        return "<Unknown>";
    }

    std::optional<std::string> OpenXrRuntime::remapSimpleControllerToTouchController(const std::string& path) const {
        if (endsWith(path, "/input/select/click") || endsWith(path, "/input/select")) {
            return rreplace(path, "/input/select", "/input/trigger");
        } else if (path == "/user/hand/right/input/menu/click" || path == "/user/hand/right/input/menu") {
            return rreplace(path, "/input/menu", "/input/a");
        } else if (path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu") {
            return path;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                   endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                   endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface") ||
                   endsWith(path, "/output/haptic")) {
            return path;
        }

        // No possible binding.
        return {};
    }

    std::optional<std::string>
    OpenXrRuntime::remapMicrosoftMotionControllerToTouchController(const std::string& path) const {
        if (path == "/user/hand/right/input/menu/click" || path == "/user/hand/right/input/menu") {
            return rreplace(path, "/input/menu", "/input/a");
        } else if (path == "/user/hand/left/input/menu/click" || path == "/user/hand/left/input/menu" ||
                   endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                   endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                   endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                   endsWith(path, "/input/trigger") || endsWith(path, "/input/trackpad") ||
                   endsWith(path, "/input/thumbstick/x") || endsWith(path, "/input/thumbstick/y") ||
                   endsWith(path, "/input/thumbstick/click") || endsWith(path, "/input/thumbstick/touch") ||
                   endsWith(path, "/input/thumbstick")) {
            return path;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                   endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                   endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface") ||
                   endsWith(path, "/output/haptic")) {
            return path;
        }

        // No possible binding.
        return {};
    }

    std::optional<std::string> OpenXrRuntime::remapViveControllerToTouchController(const std::string& path) const {
        if (path == "/user/hand/right/input/menu/click" || path == "/user/hand/right/input/menu") {
            return rreplace(path, "/input/menu", "/input/a");
        } else if (endsWith(path, "/input/trackpad/x") || endsWith(path, "/input/trackpad/y") ||
                   endsWith(path, "/input/trackpad/click") || endsWith(path, "/input/trackpad/force") ||
                   endsWith(path, "/input/trackpad/touch") || endsWith(path, "/input/trackpad")) {
            return rreplace(path, "/input/trackpad", "/input/thumbstick");
        } else if (path == "/user/hand/right/input/system/click" || path == "/user/hand/right/input/system" ||
                   endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/force") ||
                   endsWith(path, "/input/squeeze") || path == "/user/hand/left/input/menu/click" ||
                   path == "/user/hand/left/input/menu" || endsWith(path, "/input/trigger/click") ||
                   endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger")) {
            return path;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                   endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                   endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface") ||
                   endsWith(path, "/output/haptic")) {
            return path;
        }

        // No possible binding.
        return {};
    }

    std::optional<std::string> OpenXrRuntime::remapIndexControllerToTouchController(const std::string& path) const {
        if (path == "/user/hand/left/input/a/click" || path == "/user/hand/left/input/a/touch" ||
            path == "/user/hand/left/input/a") {
            return rreplace(path, "/input/a", "/input/x");
        } else if (path == "/user/hand/left/input/b/click" || path == "/user/hand/left/input/b/touch" ||
                   path == "/user/hand/left/input/b") {
            return rreplace(path, "/input/b", "/input/y");
        } else if (endsWith(path, "/input/trackpad/touch")) {
            return rreplace(path, "/input/trackpad", "/input/thumbrest");
        } else if (path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                   path == "/user/hand/right/input/a" || path == "/user/hand/right/input/b/click" ||
                   path == "/user/hand/right/input/b/touch" || path == "/user/hand/right/input/b" ||
                   path == "/user/hand/right/input/system/click" || path == "/user/hand/right/input/system" ||
                   endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                   endsWith(path, "/input/squeeze/force") || endsWith(path, "/input/squeeze") ||
                   endsWith(path, "/input/trigger/click") || endsWith(path, "/input/trigger/value") ||
                   endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick/x") ||
                   endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                   endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/thumbstick")) {
            return path;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                   endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                   endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface") ||
                   endsWith(path, "/output/haptic")) {
            return path;
        }

        // No possible binding.
        return {};
    }

    std::optional<std::string> OpenXrRuntime::remapFrameControllerToTouchController(const std::string& path) const {
        // X/Y are on the right Frame controller, but on the left Touch controller.
        if (path == "/user/hand/right/input/x/click" || path == "/user/hand/right/input/x/touch" ||
            path == "/user/hand/right/input/x" || path == "/user/hand/right/input/y/click" ||
            path == "/user/hand/right/input/y/touch" || path == "/user/hand/right/input/y") {
            return rreplace(path, "/user/hand/right", "/user/hand/left");
        } else if (path == "/user/hand/left/input/view/click" || path == "/user/hand/left/input/view") {
            return rreplace(path, "/input/view", "/input/menu");
        } else if (path == "/user/hand/right/input/a/click" || path == "/user/hand/right/input/a/touch" ||
                   path == "/user/hand/right/input/a" || path == "/user/hand/right/input/b/click" ||
                   path == "/user/hand/right/input/b/touch" || path == "/user/hand/right/input/b" ||
                   path == "/user/hand/right/input/system/click" || path == "/user/hand/right/input/system" ||
                   endsWith(path, "/input/squeeze/click") || endsWith(path, "/input/squeeze/value") ||
                   endsWith(path, "/input/squeeze") || endsWith(path, "/input/trigger/click") ||
                   endsWith(path, "/input/trigger/value") || endsWith(path, "/input/trigger/touch") ||
                   endsWith(path, "/input/trigger") || endsWith(path, "/input/thumbstick/x") ||
                   endsWith(path, "/input/thumbstick/y") || endsWith(path, "/input/thumbstick/click") ||
                   endsWith(path, "/input/thumbstick/touch") || endsWith(path, "/input/thumbstick")) {
            return path;
        } else if (endsWith(path, "/input/grip/pose") || endsWith(path, "/input/grip") ||
                   endsWith(path, "/input/aim/pose") || endsWith(path, "/input/aim") ||
                   endsWith(path, "/input/palm_ext/pose") || endsWith(path, "/input/palm_ext") ||
                   endsWith(path, "/input/grip_surface/pose") || endsWith(path, "/input/grip_surface") ||
                   endsWith(path, "/output/haptic")) {
            return path;
        }

        // No possible binding.
        return {};
    }

} // namespace virtualdesktop_openxr
