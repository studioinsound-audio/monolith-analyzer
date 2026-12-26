#pragma once

#include "SpectrumAnalyzer.h"
#include <juce_core/juce_core.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <vector>

namespace obelisk::analyzer::dsp
{
/**
 * Shared in-process Multi-Track IPC registry for MONOLITH ANALYZER.
 * - Supports watching up to 6 simultaneous peer instances with individual colors.
 * - Lazily spawns ONE lightweight background thread (20 Hz) only when at least one
 *   watcher monitors a peer whose editor window is closed.
 * - Strictly non-audio: NEVER called from processBlock().
 * - Lock DAG (deadlock-free): entryDrainLock -> spectrumStateLock -> busLock.
 */
class InterInstanceBus
{
public:
    static constexpr int kMaxWatchedPeers = 6;
    static constexpr int kColorCount = 6;

    struct PeerInfo
    {
        uint64_t id = 0;
        juce::String name;
        int colorIndex = 0;
        bool isActive = false;
    };

    InterInstanceBus() : worker(*this) {}

    ~InterInstanceBus()
    {
        worker.stopThread(2000);
    }

    uint64_t registerInstance(const juce::String& name, std::function<void()> bgDrainFn = {})
    {
        const juce::ScopedLock sl(busLock);
        const uint64_t id = nextId++;
        auto entry = std::make_shared<Entry>();
        entry->id = id;
        entry->name = name.isNotEmpty() ? name : ("Track " + juce::String(id));
        entry->colorIndex = static_cast<int>((id - 1) % static_cast<uint64_t>(kColorCount));
        entry->rawCurve.fill(-140.0f);
        entry->backgroundDrainFn = std::move(bgDrainFn);
        entries[id] = std::move(entry);
        return id;
    }

    void unregisterInstance(uint64_t id)
    {
        std::shared_ptr<Entry> removed;
        {
            const juce::ScopedLock sl(busLock);
            if (auto it = entries.find(id); it != entries.end())
            {
                removed = it->second;
                entries.erase(it);
            }
            watcherMap.erase(id);
            for (auto& [watcherId, list] : watcherMap)
                list.erase(std::remove(list.begin(), list.end(), id), list.end());
        }

        // Wait for any in-flight background drain to complete before owner destroys itself
        if (removed != nullptr)
        {
            const juce::ScopedLock dl(removed->entryDrainLock);
            removed->backgroundDrainFn = nullptr;
        }
    }

    void setInstanceName(uint64_t id, const juce::String& name)
    {
        const juce::ScopedLock sl(busLock);
        if (auto it = entries.find(id); it != entries.end())
            it->second->name = name.isNotEmpty() ? name : ("Track " + juce::String(id));
    }

    void setInstanceColor(uint64_t id, int colorIdx)
    {
        const juce::ScopedLock sl(busLock);
        if (auto it = entries.find(id); it != entries.end())
            it->second->colorIndex = ((colorIdx % kColorCount) + kColorCount) % kColorCount;
    }

    void setEditorOpen(uint64_t id, bool open)
    {
        const juce::ScopedLock sl(busLock);
        if (auto it = entries.find(id); it != entries.end())
            it->second->editorOpen.store(open, std::memory_order_release);
    }

    void setWatchedPeers(uint64_t watcherId, const std::vector<uint64_t>& peerIds)
    {
        bool needWorker = false;
        {
            const juce::ScopedLock sl(busLock);
            std::vector<uint64_t> clean;
            clean.reserve(static_cast<size_t>(kMaxWatchedPeers));
            for (uint64_t pid : peerIds)
            {
                if (pid == 0 || pid == watcherId)
                    continue;
                if (entries.find(pid) == entries.end())
                    continue;
                if (std::find(clean.begin(), clean.end(), pid) != clean.end())
                    continue;
                clean.push_back(pid);
                if (static_cast<int>(clean.size()) >= kMaxWatchedPeers)
                    break;
            }
            if (clean.empty())
                watcherMap.erase(watcherId);
            else
                watcherMap[watcherId] = std::move(clean);

            needWorker = !watcherMap.empty();
        }

        if (needWorker && !worker.isThreadRunning())
            worker.startThread();
    }

    void publishCurve(uint64_t id, const SpectrumAnalyzer::CurveArray& rawCurve, double sampleRate, bool hadFreshAudio = true)
    {
        const juce::ScopedLock sl(busLock);
        if (auto it = entries.find(id); it != entries.end())
        {
            it->second->rawCurve = rawCurve;
            it->second->sampleRate = sampleRate;
            if (hadFreshAudio)
                it->second->lastAudioMs = juce::Time::currentTimeMillis();
        }
    }

    void decayIdlePeer(uint64_t id)
    {
        const juce::ScopedLock sl(busLock);
        if (auto it = entries.find(id); it != entries.end())
        {
            const juce::int64 nowMs = juce::Time::currentTimeMillis();
            if (nowMs - it->second->lastAudioMs > 350)
            {
                for (float& v : it->second->rawCurve)
                    v = std::max(-140.0f, v - 6.0f);
            }
        }
    }

    std::vector<PeerInfo> listPeers(uint64_t excludeId) const
    {
        const juce::int64 nowMs = juce::Time::currentTimeMillis();
        const juce::ScopedLock sl(busLock);
        std::vector<PeerInfo> out;
        out.reserve(entries.size());
        for (const auto& [id, e] : entries)
        {
            if (id != excludeId)
                out.push_back({ id, e->name, e->colorIndex, (nowMs - e->lastAudioMs) < 600 });
        }
        return out;
    }

    bool copyPeerCurve(uint64_t peerId, SpectrumAnalyzer::CurveArray& outCurve, double& outSr) const
    {
        const juce::ScopedLock sl(busLock);
        if (auto it = entries.find(peerId); it != entries.end())
        {
            outCurve = it->second->rawCurve;
            outSr = it->second->sampleRate;
            return true;
        }
        return false;
    }

private:
    struct Entry
    {
        uint64_t id = 0;
        juce::String name;
        int colorIndex = 0;
        SpectrumAnalyzer::CurveArray rawCurve {};
        double sampleRate = 48000.0;
        juce::int64 lastAudioMs = 0;
        std::atomic<bool> editorOpen { false };
        juce::CriticalSection entryDrainLock;
        std::function<void()> backgroundDrainFn;
    };

    class BackgroundWorker : public juce::Thread
    {
    public:
        explicit BackgroundWorker(InterInstanceBus& o)
            : juce::Thread("MonolithIpcWorker"), owner(o) {}

        void run() override
        {
            while (!threadShouldExit())
            {
                std::vector<std::shared_ptr<Entry>> toDrain;
                {
                    const juce::ScopedLock sl(owner.busLock);
                    std::set<uint64_t> uniqueWatched;
                    for (const auto& [watcherId, list] : owner.watcherMap)
                    {
                        juce::ignoreUnused(watcherId);
                        for (uint64_t pid : list)
                            uniqueWatched.insert(pid);
                    }
                    toDrain.reserve(uniqueWatched.size());
                    for (uint64_t pid : uniqueWatched)
                    {
                        if (auto it = owner.entries.find(pid); it != owner.entries.end())
                        {
                            if (!it->second->editorOpen.load(std::memory_order_acquire))
                                toDrain.push_back(it->second);
                        }
                    }
                }

                for (auto& entry : toDrain)
                {
                    if (threadShouldExit())
                        break;
                    const juce::ScopedLock dl(entry->entryDrainLock);
                    if (entry->backgroundDrainFn)
                        entry->backgroundDrainFn();
                }

                wait(50); // 20 Hz background polling
            }
        }

    private:
        InterInstanceBus& owner;
    };

    mutable juce::CriticalSection busLock;
    uint64_t nextId = 1;
    std::map<uint64_t, std::shared_ptr<Entry>> entries;
    std::map<uint64_t, std::vector<uint64_t>> watcherMap;
    BackgroundWorker worker;
};
} // namespace obelisk::analyzer::dsp
