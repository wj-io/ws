local log = require "ws.log"
local module = require "ws.module"

local record App init: function() end
return function(watch_rounds: integer): App
return {init = function()
    local baseline = log.get_config()
    assert(baseline.rate_limit.enabled and baseline.level == "info")
    assert(log.info("audit", "event", "started", "config_version", baseline.config_version))

    -- One source line is one bucket, shared across calls at this location.
    local rejected = 0
    for i = 1, 50 do
        if log.info("noise", "sequence", i) == false then rejected = rejected + 1 end
    end
    assert(rejected > 0)

    -- All specified selectors must match; this single app instance is "app".
    local mute = log.mute({name = "temporary", module = module.self()}, 120)
    assert(log.info("temporary", "unpaired") == false) -- filtered before field validation
    module.sleep(160)
    assert(log.unmute(mute) == false) -- automatically expired
    assert(log.info("temporary", "event", "restored"))

    assert(log.set_name_enabled("disabled", false))
    assert(log.error("disabled", "ignored", true) == false)
    assert(log.set_name_enabled("disabled", nil)) -- restore file baseline

    -- Runtime overrides survive file reloads; reset clears them deliberately.
    assert(log.configure {level = "error"})
    assert(log.info("audit", "ignored", true) == false)
    assert(log.get_config().runtime_overrides.level == "error")
    assert(log.reset())
    assert(log.get_config().level == baseline.level)

    -- Optional bounded observation window for editing logging.yaml live.
    -- The default demonstration is short and exits when its work completes.
    if watch_rounds > 0 then
        for i = 1, watch_rounds do
            module.sleep(1000)
            local config = log.get_config()
            log.info("audit", "watch_round", i, "config_version", config.config_version,
                     "level", config.level, "runtime_overrides", config.runtime_overrides)
        end
    end
    assert(log.flush())
    local status = log.status()
    print("LOG_CONTROLS_OK", "suppressed=" .. status.suppressed,
          "summaries=" .. status.summaries, "overflow=" .. status.overflow_count)
end}
end
