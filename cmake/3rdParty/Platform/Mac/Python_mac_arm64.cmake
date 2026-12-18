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
o3de_set(LY_PYTHON_PACKAGE_NAME python-3.15.3-rev1-mac-a64)
o3de_set(LY_PYTHON_PACKAGE_HASH 8e6e583ad856864fb22ac7f533e7b72cdc1d90fbe0591bd8dfb07858503f9687)

# Python package relative paths
o3de_set(LY_PYTHON_BIN_PATH "python/Python.framework/Versions/Current/bin/")
o3de_set(LY_PYTHON_LIB_PATH "python/Python.framework/Versions/Current/lib")
o3de_set(LY_PYTHON_EXECUTABLE "python3")

# Python venv relative paths
o3de_set(LY_PYTHON_VENV_BIN_PATH "bin")
o3de_set(LY_PYTHON_VENV_LIB_PATH "lib")
o3de_set(LY_PYTHON_VENV_SITE_PACKAGES "${LY_PYTHON_VENV_LIB_PATH}/python3.15/site-packages")
o3de_set(LY_PYTHON_VENV_PYTHON "${LY_PYTHON_VENV_BIN_PATH}/python")

function(o3de_post_python_venv_install venv_path)
    # Noop
endfunction()
o3de_command_alias(o3de_post_python_venv_install ly_post_python_venv_install)
