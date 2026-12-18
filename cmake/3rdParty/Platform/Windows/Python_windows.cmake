#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

# Setup the Python global variables and download and associate python to the correct package

# Python package info
o3de_set(LY_PYTHON_VERSION 3.15.3)
o3de_set(LY_PYTHON_VERSION_MAJOR_MINOR 3.15)
o3de_set(LY_PYTHON_PACKAGE_NAME python-3.15.3-rev1-windows-x64)
o3de_set(LY_PYTHON_PACKAGE_HASH 74a62e8d15c68748abdb878a387d422a552301709dce3536cebb45b300befbbd)

# Python package relative paths
o3de_set(LY_PYTHON_BIN_PATH "python")
o3de_set(LY_PYTHON_LIB_PATH "Lib")
o3de_set(LY_PYTHON_EXECUTABLE "python.exe")

# Python venv relative paths
o3de_set(LY_PYTHON_VENV_BIN_PATH "Scripts")
o3de_set(LY_PYTHON_VENV_LIB_PATH "Lib")
o3de_set(LY_PYTHON_VENV_SITE_PACKAGES "${LY_PYTHON_VENV_LIB_PATH}/site-packages")
o3de_set(LY_PYTHON_VENV_PYTHON "${LY_PYTHON_VENV_BIN_PATH}/python.exe")

function(o3de_post_python_venv_install venv_path)
    # Noop
endfunction()
o3de_command_alias(o3de_post_python_venv_install ly_post_python_venv_install)
