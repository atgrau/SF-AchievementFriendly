#include "policy.h"

#include <algorithm>

namespace policy
{
    namespace
    {
        Judged judgeOne(const Plugin& plugin, const config::Config* config, const Hasher& hasher)
        {
            Judged result{ .name = plugin.name, .counts = plugin.counts, .safe = plugin.safe };

            if (!plugin.counts)
            {
                result.allowed = true;
                result.reason = "does not count as a mod for the game";
                return result;
            }

            if (plugin.safe)
            {
                result.allowed = true;
                result.reason = "achievement friendly Creation";
                return result;
            }

            const auto reject = [&](std::string reason) {
                result.reason = std::move(reason);
                result.sha256 = hasher(plugin.name).value_or("not available");
                return result;
            };

            if (!config)
                return reject("no valid configuration");

            const auto mod = std::find_if(config->mods.begin(), config->mods.end(),
                [&](const config::Mod& candidate) { return config::sameName(candidate.file, plugin.name); });
            if (mod == config->mods.end())
                return reject("not in the list");

            if (mod->sha256.empty())
            {
                result.allowed = true;
                result.reason = "in the list";
                return result;
            }

            const auto actual = hasher(plugin.name);
            if (!actual)
                return reject("in the list, but its SHA-256 could not be calculated");
            if (*actual != mod->sha256)
                return reject("in the list, but its SHA-256 is different");

            result.allowed = true;
            result.reason = "in the list, SHA-256 matches";
            return result;
        }
    }

    Verdict judge(const std::vector<Plugin>& plugins, const config::Config* config, const Hasher& hasher)
    {
        Verdict verdict;
        bool anyCounts = false;
        bool anyRejected = false;

        for (const auto& plugin : plugins)
        {
            auto judged = judgeOne(plugin, config, hasher);
            anyCounts |= judged.counts;
            anyRejected |= !judged.allowed;
            verdict.plugins.push_back(std::move(judged));
        }

        verdict.allAllowed = anyCounts && !anyRejected;
        return verdict;
    }
}
