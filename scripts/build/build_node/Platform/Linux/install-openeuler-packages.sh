#!/bin/bash

# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#

# Installs the build node packages required to build O3DE on openEuler.
# Mirrors install-ubuntu-packages.sh, but uses dnf/yum and the openEuler
# package names from package-list.openeuler-<version>.txt.

# This script must be run as root
if [[ $EUID -ne 0 ]]
then
    echo "This script must be run as root (sudo)"
    exit 1
fi

if [[ ! -f /etc/os-release ]]
then
    echo This script requires /etc/os-release to identify the distribution
    exit 1
fi

. /etc/os-release

# openEuler reports ID="openEuler", so compare case-insensitively
if [[ "${ID,,}" != "openeuler" ]]
then
    echo "This script is only supported on openEuler. Detected ID=${ID}"
    exit 1
fi

# openEuler sets VERSION_ID to the short release, e.g. "24.03"
PACKAGE_FILE_LIST=package-list.openeuler-${VERSION_ID}.txt

if [[ ! -f "${PACKAGE_FILE_LIST}" ]]
then
    echo "No package list for openEuler ${VERSION_ID} (${PACKAGE_FILE_LIST})"
    exit 1
fi

echo Reading package list ${PACKAGE_FILE_LIST}

dnf makecache

# Read each line, strip comments, and install the listed packages.
# Lines are '<package>[ / <version>]' with the same format as the Ubuntu lists.
MISSING=()
while read -r RAW_LINE || [[ -n "${RAW_LINE}" ]]
do
    LINE="${RAW_LINE%%#*}"
    # trim surrounding whitespace and the CR that a Windows checkout may leave behind
    LINE="$(echo "${LINE}" | tr -d '\r' | xargs)"
    [[ -z "${LINE}" ]] && continue

    PACKAGE="${LINE%%/*}"
    PACKAGE="$(echo "${PACKAGE}" | xargs)"

    # Let dnf decide whether the entry is already satisfied. 'rpm -q' and
    # 'dnf list --installed' cannot match names that are only provided by
    # another package (g++ -> gcc-c++, pkgconf-pkg-config -> pkgconf) or that
    # are satisfied through a file Provides (ninja-build -> /usr/bin/ninja from
    # python3-ninja on x86_64). dnf reports "Nothing to do." in that case and
    # still exits 0, so the output is used to distinguish the two outcomes.
    INSTALL_LOG="$(dnf install -y "${PACKAGE}" 2>&1)"
    INSTALL_RC=$?
    if [[ ${INSTALL_RC} -ne 0 ]]
    then
        echo "Failed to install ${PACKAGE}"
        MISSING+=("${PACKAGE}")
    elif [[ "${INSTALL_LOG}" == *"Nothing to do."* ]]
    then
        echo "${PACKAGE} already installed"
    else
        echo "Installed ${PACKAGE}"
    fi
done < <(grep -v '^[[:space:]]*$' "${PACKAGE_FILE_LIST}")

if [[ ${#MISSING[@]} -ne 0 ]]
then
    echo "The following packages could not be installed:"
    printf '  %s\n' "${MISSING[@]}"
    exit 1
fi

echo "openEuler build node packages installed"
exit 0
