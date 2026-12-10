-- QA-only recovery of ab4386f overnight single-instance REAPER torture.
local r = reaper
local root = assert(os.getenv("REAPER_TEST_ROOT"))
local phase = assert(os.getenv("SHAMBIKA_REAPER_PHASE"))
local noteCount, stressSeconds = 96, 9
local function log(s)
  local f = assert(io.open(root .. "/reaper-torture.log", "a"))
  f:write(os.date("!%H:%M:%S"), " ", s, "\n")
  f:close()
end
local function check(ok, message)
  if not ok then log("FAIL " .. message); error(message) end
end
local function file(name, mode)
  return assert(io.open(root .. "/" .. name, mode))
end
local function delay(seconds, callback)
  local start = r.time_precise()
  local function poll()
    if r.time_precise() - start >= seconds then callback() else r.defer(poll) end
  end
  r.defer(poll)
end
local function mode()
  local version = r.GetAppVersion()
  check(version == "7.86/x64", "expected REAPER 7.86/x64, found " .. version)
  local ok, value = r.GetAudioDeviceInfo("MODE")
  check(ok and value:find("Dummy", 1, true), "Dummy Audio required")
  local gotRate, rate = r.GetAudioDeviceInfo("SRATE")
  local gotSize, size = r.GetAudioDeviceInfo("BSIZE")
  check(gotRate and tonumber(rate) == 48000, "Dummy sample rate was not 48 kHz")
  check(gotSize and tonumber(size) == 512, "Dummy block size was not 512")
  log("AUDIO mode=" .. value .. " sample_rate=" .. rate .. " block=" .. size .. " version=" .. version)
end
local function checkFX(t, i)
  check(i >= 0, "Shambika scan/insert")
  local got, name = r.TrackFX_GetFXName(t, i, "")
  check(got and name:find("Shambika", 1, true), "wrong FX")
end
local function add(t, allowFallback)
  local i = r.TrackFX_AddByName(t, "VST3i: Shambika", false, -1)
  if allowFallback and i < 0 then i = r.TrackFX_AddByName(t, "Shambika", false, -1) end
  checkFX(t, i)
  return i
end
local function checkMidi(t)
  check(r.CountTrackMediaItems(t) == 1, "expected one MIDI item")
  local item = r.GetTrackMediaItem(t, 0)
  local take = item and r.GetActiveTake(item)
  check(take and r.TakeIsMIDI(take), "expected restored MIDI take")
  local got, count = r.MIDI_CountEvts(take)
  check(got and count == noteCount, "expected 96 MIDI notes")
  local firstOn, lastOn, lastOff = math.huge, 0, 0
  local byChannel = {}
  for index = 0, count - 1 do
    local ok, _, muted, startPPQ, endPPQ, channel = r.MIDI_GetNote(take, index)
    check(ok and not muted and endPPQ > startPPQ, "invalid MIDI note " .. index)
    local on = r.MIDI_GetProjTimeFromPPQPos(take, startPPQ)
    local off = r.MIDI_GetProjTimeFromPPQPos(take, endPPQ)
    firstOn = math.min(firstOn, on)
    lastOn = math.max(lastOn, on)
    lastOff = math.max(lastOff, off)
    byChannel[channel] = (byChannel[channel] or 0) + 1
  end
  for channel = 0, 5 do check(byChannel[channel] == 16, "MIDI channel not covered " .. channel) end
  check(math.abs(firstOn) < .01 and math.abs(lastOn - 9.5) < .01 and math.abs(lastOff - 9.67) < .01,
    "MIDI note timing changed")
  log(string.format("MIDI_FIXTURE note_events=%d channels=6 first_on=%.4f last_on=%.4f last_off=%.4f",
    count, firstOn, lastOn, lastOff))
  return lastOff
end
local function create()
  log("START create")
  mode()
  check(r.CountTracks(0) == 0, "fresh project required")
  r.InsertTrackAtIndex(0, true)
  local t = r.GetTrack(0, 0)
  local i = add(t, true)
  log("PASS scan/instantiate")
  check(r.TrackFX_GetNumParams(t, i) > 0, "no parameters")
  for k = 1, 30 do
    r.TrackFX_Show(t, i, 3)
    r.TrackFX_Show(t, i, 2)
    check(r.TrackFX_Delete(t, i), "delete failed")
    i = add(t, true)
    if k % 5 == 0 then log("PASS editor/insert/delete cycle " .. k) end
  end
  local item = r.CreateNewMIDIItemInProj(t, 0, 12, false)
  check(item ~= nil, "create MIDI item")
  local take = r.GetActiveTake(item)
  for k = 0, noteCount - 1 do
    local st = r.MIDI_GetPPQPosFromProjTime(take, k * .10)
    local en = r.MIDI_GetPPQPosFromProjTime(take, k * .10 + .17)
    check(r.MIDI_InsertNote(take, false, false, st, en, k % 6, 48 + k % 36, 100, false),
      "insert MIDI note " .. k)
  end
  r.MIDI_Sort(take)
  checkMidi(t)
  check(r.TrackFX_SetParamNormalized(t, i, 0, .37), "set saved parameter")
  local expected = r.TrackFX_GetParamNormalized(t, i, 0)
  check(expected == expected and expected >= 0 and expected <= 1, "saved parameter readback")
  r.Main_SaveProjectEx(0, root .. "/reaper-torture.rpp", 0)
  local saved = file("reaper-torture.rpp", "rb")
  check(saved:seek("end") > 0, "saved project empty")
  saved:close()
  log("PASS save")
  local f = file("expected.txt", "w")
  f:write(string.format("%.17g", expected))
  f:close()
  log("PASS saved parameter")
  log("PASS PHASE1")
end
local function reopen()
  log("START fresh project restore")
  mode()
  local t = r.GetTrack(0, 0)
  check(t and r.CountTracks(0) == 1 and r.TrackFX_GetCount(t) == 1, "project restore FX")
  checkFX(t, 0)
  local f = file("expected.txt", "r")
  local expected = tonumber(f:read("*a"))
  f:close()
  check(expected and math.abs(r.TrackFX_GetParamNormalized(t, 0, 0) - expected) < .01,
    "parameter restore")
  local lastOff = checkMidi(t)
  check(r.TrackFX_GetEnabled(t, 0) and not r.TrackFX_GetOffline(t, 0), "restored FX not enabled/online")
  log("PASS fresh project reload")
  local results = {}
  local function probe(label, done)
    r.OnStopButton()
    delay(.5, function()
      r.SetEditCurPos(0, false, false)
      local started = r.time_precise()
      r.OnPlayButton()
      local function poll()
        local state = r.GetPlayState()
        if (state & 1) == 0 and r.time_precise() - started < 5 then r.defer(poll); return end
        local playing = (state & 1) == 1
        local initial = r.GetPlayPosition()
        delay(.8, function()
          local pos = r.GetPlayPosition()
          local advanced = playing and (r.GetPlayState() & 1) == 1 and pos > initial + .2
          results[label] = advanced
          log("PROBE " .. label .. " playing=" .. tostring(playing) ..
            " advanced=" .. tostring(advanced) .. " position=" .. pos)
          r.OnStopButton()
          delay(.5, done)
        end)
      end
      r.defer(poll)
    end)
  end
  local i
  local function stress()
    check(results["restored-enabled"] and results["re-enabled"] and results["fresh-enabled"],
      "enabled playback did not advance")
    check(results["no-plugin"], "host transport unavailable")
    r.SetEditCurPos(0, false, false)
    check(math.abs(r.GetCursorPosition()) < .001, "stress edit cursor not at zero")
    r.OnPlayButton()
    local startDeadline = r.time_precise() + 5
    local function begin()
      if (r.GetPlayState() & 1) == 0 then
        check(r.time_precise() < startDeadline, "stress playback failed to start")
        r.defer(begin)
        return
      end
      local start = r.time_precise()
      local initial = r.GetPlayPosition()
      check(initial >= -.02 and initial < .25, "stress playback did not start at MIDI sequence head")
      local peak, cycles, writes, nextCycle = 0, 0, 0, 0
      local shown, nineLogged = false, false
      local previousPosition = initial
      local params = r.TrackFX_GetNumParams(t, i)
      check(params > 0, "fresh insertion has no parameters")
      local function poll()
        local elapsed = r.time_precise() - start
        local position = r.GetPlayPosition()
        check((r.GetPlayState() & 1) == 1, "stress transport stopped")
        check(position >= previousPosition - .002, "stress transport moved backward")
        previousPosition = position
        local l, rr = r.Track_GetPeakInfo(t, 0), r.Track_GetPeakInfo(t, 1)
        check(l == l and rr == rr and math.abs(l) < 100 and math.abs(rr) < 100, "non-finite or unbounded track meter")
        if elapsed < stressSeconds then
          peak = math.max(peak, math.abs(l), math.abs(rr))
          if elapsed >= nextCycle and cycles < 30 then
            if shown then
              r.TrackFX_Show(t, i, 2)
              shown = false
              cycles = cycles + 1
            else
              r.TrackFX_Show(t, i, 3)
              shown = true
              check(r.TrackFX_SetParamNormalized(t, i, cycles % params, (cycles % 17) / 16),
                "timed parameter write " .. cycles)
              writes = writes + 1
            end
            nextCycle = elapsed + .12
          end
        elseif not nineLogged then
          r.TrackFX_Show(t, i, 2)
          log(string.format("STRESS elapsed=%.4f position=%.4f peak=%.9g editor_cycles=%d timed_parameter_writes=%d",
            elapsed, position, peak, cycles, writes))
          check(position > 5, "transport did not advance")
          check(peak > .00001 and peak < 100, "no finite output")
          check(cycles >= 25, "insufficient editor cycles")
          check(writes >= 25, "insufficient timed parameter writes")
          nineLogged = true
        end
        if not nineLogged or position < lastOff + .25 then
          check(elapsed < 14, "playback never traversed last MIDI note and release")
          r.defer(poll)
          return
        end
        log(string.format("MIDI_WINDOW_CONTINUOUS cursor_start=0 first_reported=%.4f end=%.4f last_note_off=%.4f",
          initial, position, lastOff))
        r.OnStopButton()
        check(r.TrackFX_Delete(t, i), "remove fresh FX")
        log("PASS COMPLETE")
      end
      r.defer(poll)
    end
    r.defer(begin)
  end

  local plans = {
    {"restored-enabled"},
    {"bypassed", function()
      r.TrackFX_SetEnabled(t, 0, false)
      check(not r.TrackFX_GetEnabled(t, 0), "bypass failed")
    end},
    {"re-enabled", function()
      r.TrackFX_SetEnabled(t, 0, true)
      check(r.TrackFX_GetEnabled(t, 0), "re-enable failed")
    end},
    {"offline", function()
      r.TrackFX_SetOffline(t, 0, true)
      check(r.TrackFX_GetOffline(t, 0), "take offline failed")
    end},
    {"re-online", function()
      r.TrackFX_SetOffline(t, 0, false)
      check(not r.TrackFX_GetOffline(t, 0), "bring online failed")
    end},
    {"no-plugin", function()
      check(r.TrackFX_Delete(t, 0), "remove restored FX")
      check(r.TrackFX_GetCount(t) == 0, "no-plugin control still has FX")
    end},
    {"fresh-enabled", function() i = add(t, false) end},
  }
  local function step(k)
    local plan = plans[k]
    if not plan then stress(); return end
    if plan[2] then plan[2]() end
    probe(plan[1], function() step(k + 1) end)
  end
  delay(12, function() step(1) end)
end

if phase == "create" then create()
elseif phase == "reopen" then reopen()
else check(false, "unknown phase: " .. phase) end
