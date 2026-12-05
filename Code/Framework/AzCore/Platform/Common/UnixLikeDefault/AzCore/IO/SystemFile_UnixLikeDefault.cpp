/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/IO/SystemFile.h>
#include <AzCore/IO/FileIO.h>
#include <AzCore/Casting/numeric_cast.h>

#include <AzCore/PlatformIncl.h>
#include <AzCore/Utils/Utils.h>
#include <AzCore/std/algorithm.h>
#include <AzCore/std/limits.h>

#include <stdio.h>

#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>


namespace AZ::IO::UnixLikePlatformUtil
{
    bool CanCreateDirRecursive(char*)
    {
        // No additional checks on these platforms, tell the caller to continue
        return true;
    }
}

namespace AZ::IO
{
    namespace
    {
        static const SystemFile::FileHandleType PlatformSpecificInvalidHandle = AZ_TRAIT_SYSTEMFILE_INVALID_HANDLE;
    }
}

namespace AZ::IO
{
     SystemFile SystemFile::GetStdin()
    {
        SystemFile systemFile;
        systemFile.m_handle = STDIN_FILENO;
        systemFile.m_fileName = "/dev/stdin";
        // The destructor of the SystemFile will not close the stdin handle
        systemFile.m_closeOnDestruction = false;
        return systemFile;
    }

    SystemFile SystemFile::GetStdout()
    {
        SystemFile systemFile;
        systemFile.m_handle = STDOUT_FILENO;
        systemFile.m_fileName = "/dev/stdout";
        // The destructor of the SystemFile will not close the stdout handle
        systemFile.m_closeOnDestruction = false;
        return systemFile;
    }
    SystemFile SystemFile::GetStderr()
    {
        SystemFile systemFile;
        systemFile.m_handle = STDERR_FILENO;
        systemFile.m_fileName = "/dev/stderr";
        // The destructor of the SystemFile will not close the stderr handle
        systemFile.m_closeOnDestruction = false;
        return systemFile;
    }

    bool SystemFile::PlatformOpen(int mode, int platformFlags)
    {
        int desiredAccess = 0;
        int permissions = S_IRWXU | S_IRGRP | S_IROTH;

        bool createPath = false;
        if ((mode & SF_OPEN_READ_WRITE) == SF_OPEN_READ_WRITE)
        {
            desiredAccess = O_RDWR;
        }
        else if ((mode & SF_OPEN_READ_ONLY) == SF_OPEN_READ_ONLY)
        {
            desiredAccess = O_RDONLY;
        }
        else if ((mode & SF_OPEN_WRITE_ONLY) == SF_OPEN_WRITE_ONLY || (mode & SF_OPEN_APPEND))
        {
            desiredAccess = O_WRONLY;
        }
        else
        {
            return false;
        }

        if ((mode & SF_OPEN_CREATE_NEW) == SF_OPEN_CREATE_NEW)
        {
            desiredAccess |= O_CREAT | O_EXCL;
            createPath = (mode & SF_OPEN_CREATE_PATH) == SF_OPEN_CREATE_PATH;
        }
        else if ((mode & SF_OPEN_CREATE) ==  SF_OPEN_CREATE)
        {
            desiredAccess |= O_CREAT | O_TRUNC;
            createPath = (mode & SF_OPEN_CREATE_PATH) == SF_OPEN_CREATE_PATH;
        }
        else if ((mode & SF_OPEN_TRUNCATE))
        {
            desiredAccess |= O_TRUNC;
        }

        if (createPath)
        {
            CreatePath(m_fileName.c_str());
        }
        m_handle = open(m_fileName.c_str(), desiredAccess, permissions);

        if (m_handle == PlatformSpecificInvalidHandle)
        {
            return false;
        }
        else
        {
            if (mode & SF_OPEN_APPEND)
            {
                lseek(m_handle, 0, SEEK_END);
            }
        }

        return true;
    }

    void SystemFile::PlatformClose()
    {
        if (m_handle != PlatformSpecificInvalidHandle)
        {
            close(m_handle);
            m_handle = PlatformSpecificInvalidHandle;
        }
    }
} // namespace AZ::IO

namespace AZ::IO::Platform
{
    using FileHandleType = AZ::IO::SystemFile::FileHandleType;

    constexpr SystemFile::SizeType MaxTransferSize = AZStd::numeric_limits<int>::max();

    static bool IsRegularFile(FileHandleType handle)
    {
        struct stat fileStatus;
        return fstat(handle, &fileStatus) == 0 && S_ISREG(fileStatus.st_mode);
    }

    void Seek(FileHandleType handle, const SystemFile* systemFile, SystemFile::SeekSizeType offset, SystemFile::SeekMode mode)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            lseek(handle, offset, mode);
        }
    }

    SystemFile::SizeType Tell(FileHandleType handle, const SystemFile* systemFile)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            off_t result = lseek(handle, 0, SEEK_CUR);
            return aznumeric_cast<SizeType>(result);
        }

        return 0;
    }

    bool Eof(FileHandleType handle, const SystemFile* systemFile)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            off_t current = lseek(handle, 0, SEEK_CUR);
            if (current == (off_t)-1)
            {
                return false;
            }

            off_t end = lseek(handle, 0, SEEK_END);
            if (end == (off_t)-1)
            {
                return false;
            }

            // Reset file pointer back to from whence it came
            lseek(handle, current, SEEK_SET);

            return current == end;
        }

        return false;
    }

    AZ::u64 ModificationTime(FileHandleType handle, const SystemFile* systemFile)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            struct stat statResult;
            if (fstat(handle, &statResult) != 0)
            {
                return 0;
            }
            return aznumeric_cast<AZ::u64>(statResult.st_mtime);
        }

        return 0;
    }

    SystemFile::SizeType Read(FileHandleType handle, const SystemFile* systemFile, SizeType byteSize, void* buffer)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            if (byteSize > MaxTransferSize && IsRegularFile(handle))
            {
                AZStd::byte* cursor = static_cast<AZStd::byte*>(buffer);
                SizeType totalBytesRead = 0;
                while (totalBytesRead < byteSize)
                {
                    const ssize_t bytesRead =
                        read(handle, cursor + totalBytesRead, AZStd::min(byteSize - totalBytesRead, MaxTransferSize));
                    if (bytesRead <= 0)
                    {
                        break;
                    }
                    totalBytesRead += bytesRead;
                }
                return totalBytesRead;
            }

            ssize_t bytesRead = read(handle, buffer, byteSize);
            if (bytesRead == -1)
            {
                return 0;
            }
            return bytesRead;
        }

        return 0;
    }

    SystemFile::SizeType Write(FileHandleType handle, const SystemFile* systemFile, const void* buffer, SizeType byteSize)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            if (byteSize > MaxTransferSize && IsRegularFile(handle))
            {
                const AZStd::byte* cursor = static_cast<const AZStd::byte*>(buffer);
                SizeType totalBytesWritten = 0;
                while (totalBytesWritten < byteSize)
                {
                    const ssize_t bytesWritten =
                        write(handle, cursor + totalBytesWritten, AZStd::min(byteSize - totalBytesWritten, MaxTransferSize));
                    if (bytesWritten <= 0)
                    {
                        break;
                    }
                    totalBytesWritten += bytesWritten;
                }
                return totalBytesWritten;
            }

            ssize_t bytesWritten = write(handle, buffer, byteSize);
            if (bytesWritten == -1)
            {
                return 0;
            }
            return bytesWritten;
        }

        return 0;
    }

    void Flush(FileHandleType handle, const SystemFile* systemFile)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
        #if AZ_TRAIT_SYSTEMFILE_FSYNC_IS_DEFINED
            fsync(handle);
        #endif
        }
    }

    SystemFile::SizeType Length(FileHandleType handle, const SystemFile* systemFile)
    {
        if (handle != PlatformSpecificInvalidHandle)
        {
            struct stat stat;
            if (fstat(handle, &stat) < 0)
            {
                return 0;
            }
            return stat.st_size;
        }

        return 0;
    }

    SystemFile::SizeType Length(const char* fileName)
    {
        struct stat statResult;
        if (stat(fileName, &statResult) != 0)
        {
            return 0;
        }

        return aznumeric_cast<SystemFile::SizeType>(statResult.st_size);
    }

    bool Exists(const char* fileName)
    {
        return access(fileName, F_OK) == 0;
    }

    bool IsDirectory(const char* filePath)
    {
        struct stat result;
        if (stat(filePath, &result) == 0)
        {
            return S_ISDIR(result.st_mode);
        }
        return false;
    }
} // namespace AZ::IO::Platform
