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
o3de_set(LY_PYTHON_PACKAGE_NAME python-3.15.3-rev1-linux-a64)
o3de_set(LY_PYTHON_PACKAGE_HASH c270b1846ac17c3672659fd47b22bf013ce7bb85177b1ea03a0395e7ebf62a09)

# Python package relative paths
o3de_set(LY_PYTHON_BIN_PATH "python/bin")
o3de_set(LY_PYTHON_LIB_PATH "python/lib")
o3de_set(LY_PYTHON_EXECUTABLE "python")
o3de_set(LY_PYTHON_SHARED_LIB "libpython3.15.so.1.0")

# Python venv relative paths
o3de_set(LY_PYTHON_VENV_BIN_PATH "bin")
o3de_set(LY_PYTHON_VENV_LIB_PATH "lib")
o3de_set(LY_PYTHON_VENV_SITE_PACKAGES "${LY_PYTHON_VENV_LIB_PATH}/python3.15/site-packages")
o3de_set(LY_PYTHON_VENV_PYTHON "${LY_PYTHON_VENV_BIN_PATH}/python")

function(o3de_post_python_venv_install venv_path)

    # We need to create a symlink to the shared library in the venv
    execute_process(COMMAND ln -s -f "${PYTHON_PACKAGES_ROOT_PATH}/${LY_PYTHON_PACKAGE_NAME}/${LY_PYTHON_LIB_PATH}/${LY_PYTHON_SHARED_LIB}" ${LY_PYTHON_SHARED_LIB}
                    WORKING_DIRECTORY "${PYTHON_VENV_PATH}/${LY_PYTHON_VENV_LIB_PATH}"
                    RESULT_VARIABLE command_result)
    if (NOT ${command_result} EQUAL 0)
        message(WARNING "Unable to create a venv shared library link.")
    endif()

endfunction()
o3de_command_alias(o3de_post_python_venv_install ly_post_python_venv_install)
