#include "filter.h"

#include "log.h"

#include <algorithm>
#include <atomic>
#include <mutex>

namespace filter
{
    namespace
    {
        game::Addresses game_;
        std::optional<config::Config> config_;
        policy::Hasher hasher_;
        std::function<catalog::Files()> safeCreations_;

        std::mutex mutex_;
        std::atomic<bool> ready_{};
        bool applied_{};
        bool readFailed_{};
        bool answerLogged_{};

        // last judged plugins, so that files are not read again while nothing changes
        std::optional<std::vector<policy::Plugin>> lastPlugins_;
        bool lastAllowed_{};

        bool same(const std::vector<policy::Plugin>& a, const std::vector<policy::Plugin>& b)
        {
            return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                [](const auto& x, const auto& y) { return x.counts == y.counts && x.safe == y.safe && x.name == y.name; });
        }

        void report(const policy::Verdict& verdict)
        {
            size_t listed = 0;
            size_t counting = 0;
            size_t rejected = 0;
            for (const auto& plugin : verdict.plugins)
            {
                counting += plugin.counts;
                listed += plugin.counts && plugin.allowed && !plugin.safe;
                rejected += !plugin.allowed;
                logger::line("[{}] {} - {}", plugin.allowed ? "OK" : "NO", plugin.name, plugin.reason);
                if (!plugin.sha256.empty())
                    logger::line("     sha256 = \"{}\"", plugin.sha256);
            }

            if (counting == 0)
                logger::write("Result: no loaded plugin counts as a mod, nothing to filter");
            else if (rejected != 0)
                logger::line("Result: {} plugin(s) not allowed, the game's answer is not changed", rejected);
            else if (!applied_)
                logger::write("Result: every mod is allowed, but the filter is NOT applied");
            else
                logger::line("Result: filter applied, {} mod(s) from the list do not count", listed);
        }

        // Requires mutex_
        bool allAllowed()
        {
            auto plugins = game::loadedPlugins(game_);
            if (!plugins)
            {
                if (!readFailed_)
                    logger::write("Error: the plugin list could not be read, the game's answer is not changed");
                readFailed_ = true;
                lastPlugins_.reset();
                return false;
            }

            readFailed_ = false;

            // When one active mod is not achievement friendly, the game also counts the Creations that are
            const auto safe = safeCreations_();
            for (auto& plugin : *plugins)
                plugin.safe = plugin.counts && std::any_of(safe.begin(), safe.end(), [&](const auto& file) { return config::sameName(file, plugin.name); });

            if (!lastPlugins_ || !same(*lastPlugins_, *plugins))
            {
                const auto verdict = policy::judge(*plugins, config_ ? &*config_ : nullptr, hasher_);
                report(verdict);
                lastAllowed_ = verdict.allAllowed;
                lastPlugins_ = std::move(plugins);
            }
            return lastAllowed_;
        }
    }

    void prepare(const game::Addresses& addresses, std::optional<config::Config> config, policy::Hasher hasher,
        std::function<catalog::Files()> safeCreations)
    {
        game_ = addresses;
        config_ = std::move(config);
        hasher_ = std::move(hasher);
        safeCreations_ = std::move(safeCreations);
    }

    void dataLoaded(bool applied)
    {
        try
        {
            const std::scoped_lock lock(mutex_);
            applied_ = applied;
            allAllowed();
            ready_ = true;
        }
        catch (...)
        {
            logger::write("Error: the plugins could not be judged, the game's answer is not changed");
        }
    }

    uint32_t check(game::PluginArray* plugins, uint8_t** result)
    {
        const bool alreadyModded = **result != 0;
        const auto answer = game_.check(plugins, result);
        if (alreadyModded || **result == 0 || !ready_)
            return answer;

        try
        {
            const std::scoped_lock lock(mutex_);
            if (!allAllowed())
                return answer;

            if (!answerLogged_)
                logger::write("The game asked about mods and the filter answered \"no mods\"");
            answerLogged_ = true;
        }
        catch (...)
        {
            return answer;
        }

        // what the game answers when there are no mods: not modded, continue with the next list
        **result = 0;
        return 1;
    }
}
