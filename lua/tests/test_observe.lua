package.path = (arg[0]:match("^(.*)[/\\]") or ".") .. "/?.lua;" .. package.path
local H = require("helper")
local observe = require("ow2ds.observe")
local poller_mod = require("ow2ds.poller")
local state_mod = require("ow2ds.state")

local fire = { ProfileType = 4, WeaponStartPos = 4, WeaponEndPos = 6, WeaponStrength = 6 }
local medkit = { PresentationEffect = 0, BaseColour = { R = 0, G = 255, B = 0 } }

-- The same wiring as main.lua: the real poller and state get the split snapshot; the observer the whole one.
local function rig(modes)
  local r = { poller = poller_mod.new(), state = state_mod.new(), sent = {} }
  r.obs = observe.new{ modes = modes }
  function r.step(snap)
    local real = r.obs:split(snap)
    for _, ev in ipairs(r.poller:events(real)) do
      for _, line in ipairs(r.state:handle(ev)) do r.sent[#r.sent + 1] = line end
    end
    return r.obs:step(snap, r.state)
  end
  return r
end
local function W() return { id = "A", fire = fire } end

-- off or on: nothing is split off and the observer says nothing
do
  local r = rig({ pause = true, rechamber = false, lightbar_poison = true, lightbar_medkit = true })
  H.eq(r.obs.active, false, "no feature observed: inactive")
  H.list_eq(r.step({ weapon = W(), paused = true }), {}, "nothing to say")
  H.truthy(table.concat(r.sent, "|"):find("haptics pause", 1, true), "pause on: acts")
end

-- pause observed: the read runs, nothing is sent, and the would-be lines are reported, start and end
do
  local r = rig({ pause = "observe" })
  H.eq(r.obs.active, true, "active")
  r.step({ weapon = W() })
  local n = #r.sent
  local said = r.step({ weapon = W(), paused = true })
  H.eq(#r.sent, n, "observe: nothing sent")
  H.list_eq(said, { "hold starts: pause", "would send: trigger right off", "would send: haptics pause" }, "the hold and what it would send (the left trigger, with no aim profile, is already off)")
  H.list_eq(r.step({ weapon = W(), paused = true }), {}, "steady: nothing new")
  said = r.step({ weapon = W(), paused = false })
  H.list_eq(said, { "hold ends: pause", "would send: trigger right weapon 4 6 6", "would send: haptics resume" }, "and its end")
  H.eq(#r.sent, n, "still nothing sent")
end

-- light bar states observed one by one; the snapshot given is not changed
do
  local r = rig({ lightbar_medkit = "observe", lightbar_poison = true })
  local snap = { weapon = W(), bars = { MedKit = medkit } }
  local real = r.obs:split(snap)
  H.eq(real.bars.MedKit, nil, "the observed state is split off")
  H.truthy(snap.bars.MedKit, "the original keeps it")
  H.list_eq(r.step(snap), { "light bar state enters: MedKit", "would send: lightbar solid 0 255 0" }, "would show the med kit")
  local poison = { PresentationEffect = 0, BaseColour = { R = 1, G = 2, B = 3 } }
  H.eq(r.obs:split({ bars = { ZyraniumPoisoning = poison } }).bars.ZyraniumPoisoning, poison, "a feature that is on passes through")
  H.eq(r.obs:split({ bars = nil }).bars, nil, "no bars read: still none")
end

-- rechamber observed
do
  local r = rig({ rechamber = "observe" })
  r.step({ weapon = W() })
  H.eq(r.obs:split({ rechambering = true }).rechambering, nil, "split off")
  H.list_eq(r.step({ weapon = W(), rechambering = true }), { "hold starts: rechamber", "would send: trigger right off" }, "would release the fire trigger")
end
H.done("observe")
