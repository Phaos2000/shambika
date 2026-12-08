-- Eight-instance REAPER host session smoke/stress, not a dropout meter.
-- Run via the create/reopen wrappers on a disposable CI runner.
local r=reaper
local root=assert(os.getenv("REAPER_TEST_ROOT"))
local logfile=root.."/reaper-session.log"
local count=assert(tonumber(os.getenv("QA_INSTANCES")))
local function log(s)
  local f=assert(io.open(logfile,"a"))
  f:write(os.date("!%H:%M:%S")," ",s,"\n"); f:close()
end
local function check(b,msg)
  if not b then log("FAIL "..msg); error(msg) end
end
local function find(t,i,name)
  for p=0,r.TrackFX_GetNumParams(t,i)-1 do
    local ok,n=r.TrackFX_GetParamName(t,i,p,"")
    if ok and n==name then return p end
  end
  check(false,"missing parameter "..name)
end
local function set(t,i,name,value)
  local p=find(t,i,name)
  check(r.TrackFX_SetParamNormalized(t,i,p,value),"set "..name)
  local v=r.TrackFX_GetParamNormalized(t,i,p)
  check(math.abs(v-value)<0.02,"read back "..name)
  return v
end
local function mode()
  local resource=r.GetResourcePath()
  log("RESOURCE "..resource)
  local function norm(path) return path:gsub("\\","/"):lower() end
  check(norm(resource)==norm(assert(os.getenv("QA_HOST_DIR"))),"REAPER resource path is not isolated")
  local ok,m=r.GetAudioDeviceInfo("MODE")
  local wantsHardware=os.getenv("QA_DEVICE_MODE")=="Hardware"
  local isDummy=ok and m:find("Dummy",1,true)~=nil
  check(ok and m~="" and isDummy~=wantsHardware,"unexpected audio mode "..tostring(m))
  if wantsHardware then
    local out,device=r.GetAudioDeviceInfo("IDENT_OUT")
    check(out and device==os.getenv("QA_OUTPUT_DEVICE"),"requested output device not active: "..tostring(device))
    log("OUTPUT "..device)
  end
  log("REAPER "..r.GetAppVersion().." mode="..m)
  for _,key in ipairs({"SRATE","BSIZE"}) do
    local got,v=r.GetAudioDeviceInfo(key)
    log(key.."="..tostring(got).." "..tostring(v))
    local wanted=tonumber(os.getenv(key=="SRATE" and "QA_SAMPLE_RATE" or "QA_BLOCK_SIZE"))
    check(got and tonumber(v)==wanted,"audio setting "..key.." differs from "..tostring(wanted))
  end
end
local function later(seconds,fn)
  local start=r.time_precise()
  local function poll()
    if r.time_precise()-start>=seconds then fn() else r.defer(poll) end
  end
  r.defer(poll)
end
local function gettrack(j)
  local t=r.GetTrack(0,j-1)
  check(t~=nil,"missing track "..j)
  check(r.TrackFX_GetCount(t)==1,"track "..j.." must contain exactly one FX")
  local ok,n=r.TrackFX_GetFXName(t,0,"")
  check(ok and n:find("Shambika",1,true),"wrong FX track "..j)
  return t
end
local function verify_peaks(peaks,label)
  for j=1,count do
    check(peaks[j]>1e-6 and peaks[j]<100,label.." track "..j.." no finite audio")
    log(label.." track="..j.." peak="..string.format("%.9g",peaks[j]))
  end
end
local function playback(seconds,actions,done)
  r.OnStopButton()
  later(.5,function()
    r.SetEditCurPos(0,false,false)
    r.OnPlayButton()
    local start=r.time_precise()
    local function begin()
      if (r.GetPlayState()&1)==0 then
        check(r.time_precise()-start<5,"transport failed to start")
        r.defer(begin); return
      end
      local beginTime=r.time_precise()
      local initial=r.GetPlayPosition()
      local peaks={}
      for j=1,count do peaks[j]=0 end
      local step=1
      local function poll()
        local elapsed=r.time_precise()-beginTime
        check((r.GetPlayState()&1)==1,"transport unexpectedly stopped")
        while actions[step] and elapsed>=actions[step][1] do
          actions[step][2](); step=step+1
        end
        for j=1,count do
          local t=gettrack(j)
          for c=0,1 do
            local x=r.Track_GetPeakInfo(t,c)
            check(x==x and math.abs(x)<100,"nonfinite/unbounded track meter "..j)
            peaks[j]=math.max(peaks[j],math.abs(x))
          end
        end
        if elapsed<seconds then r.defer(poll); return end
        local pos=r.GetPlayPosition()
        check(pos>initial+seconds*.55,"transport did not advance enough")
        check(step>#actions,"not all lifecycle actions executed")
        r.OnStopButton()
        log("TRANSPORT seconds="..seconds.." advanced="..(pos-initial))
        verify_peaks(peaks,"PLAYBACK")
        later(.5,done)
      end
      r.defer(poll)
    end
    r.defer(begin)
  end)
end
local function create()
  mode()
  check(r.CountTracks(0)==0,"fresh project required")
  local expected=assert(io.open(root.."/expected.tsv","w"))
  for j=1,count do
    r.InsertTrackAtIndex(j-1,true)
    local t=r.GetTrack(0,j-1)
    check(t~=nil,"insert track")
    r.GetSetMediaTrackInfo_String(t,"P_NAME","Shambika "..j,true)
    r.SetMediaTrackInfo_Value(t,"D_VOL",0.08)
    local i=r.TrackFX_AddByName(t,"VST3i: Shambika",false,-1)
    if i<0 then i=r.TrackFX_AddByName(t,"Shambika",false,-1) end
    check(i==0,"insert instrument "..j)
    gettrack(j)
    for v=1,6 do
      set(t,i,"Voice "..v.." Part",1/6)
      -- Normalized card selector: exercise homogeneous and mixed routing.
      local card=(j<=4) and ((j-1)%3) or ((j+v)%3)
      set(t,i,"Voice "..v.." Filter Card",card/3)
    end
    local cutoff=set(t,i,"P1 Cutoff",.45+.045*j)
    expected:write(j,"\t",string.format("%.17g",cutoff),"\n")
    local item=r.CreateNewMIDIItemInProj(t,0,24,false)
    check(item~=nil,"create MIDI item "..j)
    local take=r.GetActiveTake(item)
    for k=0,31 do
      local st=r.MIDI_GetPPQPosFromProjTime(take,k*.7)
      local en=r.MIDI_GetPPQPosFromProjTime(take,k*.7+.58)
      for _,note in ipairs({48,52,55,60,64,67}) do
        check(r.MIDI_InsertNote(take,false,false,st,en,0,note+j%3,100,false),"insert chord")
      end
    end
    r.MIDI_Sort(take)
    log("INSERT track="..j.." cutoff="..cutoff)
  end
  expected:close()
  later(12,function()
    playback(8,{},function()
      r.Main_SaveProjectEx(0,root.."/reaper-session.rpp",0)
      log("PASS PHASE1")
    end)
  end)
end
local function reopen()
  mode()
  check(r.CountTracks(0)==count,"restored track count")
  local expected={}
  local f=assert(io.open(root.."/expected.tsv","r"))
  for line in f:lines() do
    local j,v=line:match("^(%d+)\t([%d%.eE+-]+)$")
    check(j and v,"bad saved parameter record")
    expected[tonumber(j)]=tonumber(v)
  end
  f:close()
  for j=1,count do
    local t=gettrack(j)
    check(r.CountTrackMediaItems(t)==1,"restored MIDI track "..j)
    check(r.TrackFX_GetEnabled(t,0) and not r.TrackFX_GetOffline(t,0),"restored instance disabled "..j)
    local p=find(t,0,"P1 Cutoff")
    check(expected[j] and math.abs(r.TrackFX_GetParamNormalized(t,0,p)-expected[j])<0.01,
          "independent restored cutoff "..j)
  end
  log("PASS "..count.." independent instance cutoffs recalled")
  local actions={}
  for j=1,count do
    local track=j
    actions[#actions+1]={.3+(j-1)*.35,function()
      local t=gettrack(track)
      r.TrackFX_Show(t,0,3)
      check(r.TrackFX_GetFloatingWindow(t,0)~=nil,"editor window did not open")
      set(t,0,"P1 Cutoff",.85-.04*track)
      r.TrackFX_Show(t,0,2)
      log("EDITOR track="..track)
    end}
  end
  actions[#actions+1]={3.4,function()
    local t=gettrack(1); r.TrackFX_SetEnabled(t,0,false)
    check(not r.TrackFX_GetEnabled(t,0),"bypass failed"); log("BYPASS track=1")
  end}
  actions[#actions+1]={4.4,function()
    local t=gettrack(1); r.TrackFX_SetEnabled(t,0,true)
    check(r.TrackFX_GetEnabled(t,0),"re-enable failed"); log("RE-ENABLE track=1")
  end}
  actions[#actions+1]={5.5,function()
    local t=gettrack(math.min(2,count)); r.TrackFX_SetOffline(t,0,true)
    check(r.TrackFX_GetOffline(t,0),"offline failed"); log("OFFLINE track="..math.min(2,count))
  end}
  actions[#actions+1]={6.5,function()
    local t=gettrack(math.min(2,count)); r.TrackFX_SetOffline(t,0,false)
    check(not r.TrackFX_GetOffline(t,0),"re-online failed"); log("RE-ONLINE track="..math.min(2,count))
  end}
  later(12,function()
    playback(10,actions,function()
      -- A second fresh playback requires every instance to be audible
      -- after bypass/offline/editor automation, not merely before it.
      playback(6,{},function()
        for j=1,count do
          local t=gettrack(j)
          check(r.TrackFX_GetEnabled(t,0) and not r.TrackFX_GetOffline(t,0),"post-stress instance disabled")
          check(r.TrackFX_Delete(t,0),"teardown track "..j)
        end
        log("PASS COMPLETE")
      end)
    end)
  end)
end
local function factory()
  mode()
  check(r.CountTracks(0)==0,"factory probe requires fresh project")
  r.InsertTrackAtIndex(0,true)
  local t=r.GetTrack(0,0)
  r.SetMediaTrackInfo_Value(t,"D_VOL",0.05)
  local i=r.TrackFX_AddByName(t,"VST3i: Shambika",false,-1)
  check(i==0,"factory probe: exact VST3 insert")
  set(t,i,"P1 Cutoff",1)
  local p=find(t,i,"P1 Cutoff")
  local item=r.CreateNewMIDIItemInProj(t,0,6,false)
  local take=r.GetActiveTake(item)
  -- ROM bank 0, MIDI channel 1, known firmware slot 7 has cutoff zero.
  for _,msg in ipairs({{.6,0xb0,0,0},{1.0,0xc0,7,0}}) do
    local ppq=r.MIDI_GetPPQPosFromProjTime(take,msg[1])
    check(r.MIDI_InsertCC(take,false,false,ppq,msg[2],0,msg[3],msg[4]),"factory MIDI fixture")
  end
  r.MIDI_Sort(take)
  later(6,function()
    r.SetEditCurPos(0,false,false)
    r.OnPlayButton()
    local t0=r.time_precise()
    local function probe()
      local pos=r.GetPlayPosition()
      if pos<1.5 then
        check(r.time_precise()-t0<12,"factory transport failed")
        r.defer(probe)
        return
      end
      local value=r.TrackFX_GetParamNormalized(t,0,p)
      if value>1e-6 then
        check(r.time_precise()-t0<6,"factory slot 007 did not set cutoff zero: "..value)
        r.defer(probe)
        return
      end
      r.OnStopButton()
      r.Main_SaveProjectEx(0,root.."/factory-007.rpp",0)
      log("PASS FACTORY slot=007 cutoff-before=1 cutoff-after="..value)
    end
    r.defer(probe)
  end)
end
if SESSION_PHASE=="factory" then factory()
elseif SESSION_PHASE=="create" then create()
elseif SESSION_PHASE=="reopen" then reopen()
else check(false,"unknown session phase") end
