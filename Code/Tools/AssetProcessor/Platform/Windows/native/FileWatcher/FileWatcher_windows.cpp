/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/std/tuple.h>
#include <AzCore/std/utils.h>
#include <native/FileWatcher/FileWatcher.h>
#include <native/FileWatcher/FileWatcher_platform.h>
#include <QDir>
#include <QSet>
#include <QString>

bool FileWatcher::PlatformStart()
{
    m_platformImpl->m_ioHandle.reset(::CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 1));
    if (!m_platformImpl->m_ioHandle)
    {
        return false;
    }

    for (const auto& [directory, recursive] : m_folderWatchRoots)
    {
        if (QDir(directory).exists() && !m_platformImpl->AddWatchFolder(directory, recursive))
        {
            return false;
        }
    }
    return !m_platformImpl->m_folderRootWatches.empty();
}

bool FileWatcher::PlatformImplementation::AddWatchFolder(QString root, bool recursive)
{
    HandleUniquePtr directoryHandle{::CreateFileW(
        root.toStdWString().data(),
        FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
        nullptr
    )};

    if (directoryHandle.get() == INVALID_HANDLE_VALUE)
    {
        AZ_Warning("FileWatcher", false, "Failed to start watching %s", root.toUtf8().constData());
        return false;
    }

    // Associate this file handle with our existing io completion port handle
    if (!::CreateIoCompletionPort(directoryHandle.get(), m_ioHandle.get(), /*CompletionKey =*/ static_cast<ULONG_PTR>(PlatformImplementation::EventType::FileRead), 1))
    {
        return false;
    }

    auto id = AZStd::make_unique<OVERLAPPED>();
    auto* idp = id.get();
    const auto& [folderWatch, inserted] = m_folderRootWatches.emplace(AZStd::piecewise_construct, AZStd::forward_as_tuple(idp),
        AZStd::forward_as_tuple(AZStd::move(id), AZStd::move(directoryHandle), root, recursive));

    if (!inserted)
    {
        return false;
    }

    if (!folderWatch->second.ReadChanges())
    {
        m_folderRootWatches.erase(idp);
        return false;
    }

    return true;
}

bool FileWatcher::PlatformImplementation::FolderRootWatch::ReadChanges()
{
    // Register to get directory change notifications for our directory handle
    return ::ReadDirectoryChangesW(
        m_directoryHandle.get(),
        &m_fileNotifyInformationList,
        sizeof(m_fileNotifyInformationList),
        m_recursive,
        FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_DIR_NAME | FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_FILE_NAME,
        nullptr,
        m_overlapped.get(),
        nullptr
    );
}

void FileWatcher::PlatformStop()
{
    if (m_thread.joinable())
    {
        // Wake the worker if it is blocked in GetQueuedCompletionStatus.
        ::PostQueuedCompletionStatus(m_platformImpl->m_ioHandle.get(), 0, static_cast<ULONG_PTR>(PlatformImplementation::EventType::Shutdown), nullptr);
        m_thread.join();
    }

    // Each remaining watch owns one outstanding read.
    // Keep its buffer alive until completion, even on cancellation.
    auto& watches = m_platformImpl->m_folderRootWatches;
    for (const auto& [id, watch] : watches)
    {
        ::CancelIoEx(watch.m_directoryHandle.get(), id);
    }
    while (!watches.empty())
    {
        DWORD bytes = 0;
        ULONG_PTR key = 0;
        LPOVERLAPPED id = nullptr;
        // Canceled reads return FALSE with a valid id.
        // A queued shutdown message has no id.
        ::GetQueuedCompletionStatus(m_platformImpl->m_ioHandle.get(), &bytes, &key, &id, INFINITE);
        watches.erase(id);
    }
    m_platformImpl->m_ioHandle.reset();
}

void FileWatcher::WatchFolderLoop()
{
    LPOVERLAPPED directoryId = nullptr;
    ULONG_PTR completionKey = 0;

    m_startedSignal = true; // signal that we are no longer going to drop any events.

    while (!m_shutdownThreadSignal)
    {
        DWORD dwByteCount = 0;
        const bool completed = ::GetQueuedCompletionStatus(m_platformImpl->m_ioHandle.get(), &dwByteCount, &completionKey, &directoryId, INFINITE) != 0;
        if (!directoryId)
        {
            break;
        }
        if (completed && !m_shutdownThreadSignal)
        {
            const auto foundFolderRoot = m_platformImpl->m_folderRootWatches.find(directoryId);
            if (foundFolderRoot == end(m_platformImpl->m_folderRootWatches))
            {
                continue;
            }

            PlatformImplementation::FolderRootWatch& folderRoot = foundFolderRoot->second;
            // An empty completion has no records to process, but the watch still needs another read.
            DWORD offset = dwByteCount;
            for (
                const FILE_NOTIFY_INFORMATION* pFileNotifyInformation = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(&folderRoot.m_fileNotifyInformationList);
                offset;
                pFileNotifyInformation = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(reinterpret_cast<const char*>(pFileNotifyInformation) + offset)
            ){
                const QString file = QDir::toNativeSeparators(QDir(folderRoot.m_directoryRoot)
                    .filePath(QString::fromWCharArray(pFileNotifyInformation->FileName, pFileNotifyInformation->FileNameLength / 2)));

                switch (pFileNotifyInformation->Action)
                {
                case FILE_ACTION_ADDED:
                case FILE_ACTION_RENAMED_NEW_NAME:
                    rawFileAdded(file);
                    break;
                case FILE_ACTION_REMOVED:
                case FILE_ACTION_RENAMED_OLD_NAME:
                    rawFileRemoved(file);
                    break;
                case FILE_ACTION_MODIFIED:
                    // note that changing a files size, attributes, data, modified time, create time, all count as individual modifies
                    // and may send multiple events asynchronously.
                    rawFileModified(file);
                    break;
                }

                offset = pFileNotifyInformation->NextEntryOffset;
            }

            if (folderRoot.ReadChanges())
            {
                continue;
            }
        }
        m_platformImpl->m_folderRootWatches.erase(directoryId);
    }
}
