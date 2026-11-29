local dir = assert(app.current().entry:match("^(.*)/[^/]+$"))
local appId = dir:match("/([^/]+)$") or "pool"
local core = require(dir .. "/modules/pool.so")
if core.popupFont then print("[pool] dialogue font glyphs: " .. core.popupFont(dir)) end
local path = dir .. "/pool-save-"
if core.enableTank then
  core.enableTank()
  path = dir .. "/pool-collection-save-"
end
local generation, lastRequest, outcome = 0, string.rep("\0",4), 2
-- Outcome 2 reserves an empty command slot, so command id zero is valid.
local durable = false
-- Keep the last 32 transactions across reconnects, including the current ID.
-- Consumables can legitimately be bought repeatedly with *different* IDs.
local receipts={}
local labels,pendingLabels
local stationClock=dofile(dir.."/clock.lua")(core,file,time,dir.."/pool-timezone.txt")
local function loadslot(slot)
  local b = file.getcontents(path .. slot)
  if type(b) ~= "string" or #b < 16 or #b>42000 then return end
  local counter, id, ok, sum, index = string.unpack("<I4c4BI4", b)
  local payload = b:sub(index)
  local check = 0
  for i=1,9 do check=(check*31+b:byte(i)) & 0xffffffff end
  for i=1,#payload do check=(check*31+payload:byte(i)) & 0xffffffff end
  if check~=sum or ok>2 then return end
  local older,names={},nil
  local prefix=payload:sub(1,4)
  if prefix=="LPR1" or prefix=="LPR2" then
    local n=payload:byte(5)
    if not n or n>31 or #payload<=5+5*n then return end
    for k=1,n do
      local receipt=payload:sub(6+5*(k-1),5+5*k)
      if receipt:byte(5)>1 then return end
      older[k]=receipt
    end
    local from=6+5*n
    if prefix=="LPR2" then
      if #payload<from+2 then return end
      local length,start=string.unpack("<I2",payload,from)
      if length==0 or length>26000 or #payload<start+length then return end
      names=payload:sub(start,start+length-1)
      from=start+length
    end
    payload=payload:sub(from)
  end
  return {counter,id,ok,payload,older,names}
end
local slots={}
for i=0,1 do local b=loadslot(i);if b then table.insert(slots,b) end end
table.sort(slots,function(a,b)return a[1]>b[1] end)
for _,b in ipairs(slots) do
  if core.restore(b[4])==1 then
    generation,lastRequest,outcome,receipts,pendingLabels=b[1],b[2],b[3],b[5],b[6]
    durable=true;break
  end
end
local startupOffline=durable and core.offlineAward~=nil
local offlineNotice
local function writeSlot(payload,old,id,result,names,verify)
  if type(payload)~="string" or #payload==0 then return end
  local embedded=names and string.pack("<I2",#names)..names or ""
  payload=(names and "LPR2" or "LPR1")..string.char(#old)..table.concat(old)..embedded..payload
  local head=string.pack("<I4c4B",generation+1,id,result)
  local sum=0
  for i=1,#head do sum=(sum*31+head:byte(i)) & 0xffffffff end
  for i=1,#payload do sum=(sum*31+payload:byte(i)) & 0xffffffff end
  local target=path..((generation+1)%2)
  local record=head..string.pack("<I4",sum)..payload
  return file.putcontents(target,record) and (not verify or file.getcontents(target)==record)
end
local function persist()
  if pendingLabels and labels and labels.flush() then pendingLabels=nil end
  if core.offlineCheckpoint and not startupOffline then core.offlineCheckpoint(stationClock.epoch() or 0) end
  if writeSlot(core.save(),receipts,lastRequest,outcome,pendingLabels,offlineNotice~=nil) then
    generation=generation+1;durable=true;core.saved()
    if offlineNotice~=nil then
      core.voiceCaption("离线获取 "..offlineNotice.." 份样本")
      offlineNotice=nil
    end
    return true
  end
end
local function reply(b) ipc.send("pool-link","out",b) end
local snapshot,detail,epoch="","",0
local history={}
local source={cmd=1,cmd4=4,cmd5=5,cmd6=6,cmd8=8,cmd10=10,cmd12=12,cmd14=14,cmd16=16,cmd18=18,cmd20=20}
local shellId,shellResult
local peerFormat=1
local applyControls
-- Older catalogs have no rows for species 12..15. Compact both live arrays
-- in the same order; pointer slots stay at their original recall indices.
local function oldCatalog(full,identity,care,kind)
  local limit=kind>=8 and 16 or 12
  local fish,live,archive={}, {}, {}
  local careLive,careArchive,partners,visibleIds={}, {}, {}, {}
  local zeroId=string.rep("\0",4)
  for slot=0,math.min(10,full:byte(12))-1 do
    local record=full:sub(17+slot*6,22+slot*6)
    if record:byte()<limit then
      fish[#fish+1]=record
      if #identity==180 then
        local entry=identity:sub(5+slot*8,12+slot*8)
        live[#live+1]=entry;visibleIds[entry:sub(1,4)]=true
      end
      if #care==130 then
        careLive[#careLive+1]=care:sub(9+slot*3,11+slot*3)
        partners[#partners+1]=care:sub(75+slot*4,78+slot*4)
      end
    end
  end
  local count=#fish
  local recall=full:byte(134)
  if #identity==180 then
    for slot=0,11 do
      local record=identity:sub(85+slot*8,92+slot*8)
      local field=care:sub(39+slot*3,41+slot*3)
      if record:byte(5)>=limit then
        record=string.rep("\0",8);field=string.rep("\0",3)
        if recall==slot+1 then recall=0 end
      end
      archive[#archive+1]=record;careArchive[#careArchive+1]=field
    end
    identity=identity:sub(1,4)..table.concat(live)..string.rep("\0",8*(10-count))..table.concat(archive)
  end
  if #care==130 then
    for i,id in ipairs(partners) do
      if id~=zeroId and not visibleIds[id] then
        partners[i]=zeroId
        local action=careLive[i]:byte(3)
        if action==1 or action==2 then careLive[i]=careLive[i]:sub(1,2).."\0" end
      end
    end
    care=care:sub(1,8)..table.concat(careLive)..string.rep("\0",3*(10-count))..table.concat(careArchive)..
         table.concat(partners)..string.rep("\0",4*(10-count))..care:sub(115)
  end
  local mask=(1<<limit)-1
  local seen=string.unpack("<I2",full,9)&mask
  local shiny=string.unpack("<I2",full,132)&mask
  local prefix=full:sub(1,8)..string.pack("<I2",seen)..full:sub(11,11)..string.char(count)..
         full:sub(13,16)..table.concat(fish)..string.rep("\0",6*(10-count))..
         full:sub(77,130)..string.pack("<BI2BB",kind==10 and 15 or kind==8 and 7 or 3,shiny,recall,full:byte(135))
  if limit==16 then prefix=prefix..full:sub(136,159) end
  return prefix,identity,care
end
local function legacySnapshot(full)
  local parts={full:sub(1,11),string.char(math.min(6,full:byte(12))),full:sub(13,16)}
  for slot=0,5 do
    local i=17+6*slot
    local fish=full:sub(i,i+5)
    if fish:byte(5)==5 then fish=fish:sub(1,4).."\0"..fish:sub(6) end
    parts[#parts+1]=fish
  end
  parts[#parts+1]=full:sub(77,124)
  return table.concat(parts)
end
local function applyCommand(b,format)
    local id=b:sub(1,4)
    -- Subtitle bytes and receipts are connection-local. Neither belongs in an SD journal.
    if format>=18 and b:byte(6)>=0x11 and b:byte(6)<=0x13 then
      if id~=shellId then shellResult=core.command(b:sub(5),format);shellId=id end
      return shellResult
    end
    if lastRequest~=id or outcome==2 then
      for _,record in ipairs(receipts) do
        if record:sub(1,4)==id then return record:byte(5) end
      end
      if outcome~=2 then
        if not durable and not persist() then return end
        if #receipts==31 then table.remove(receipts,1) end
        receipts[#receipts+1]=lastRequest..string.char(outcome)
      end
      outcome=core.command(b:sub(5),format)
      if outcome==1 then applyControls(core.controls()) end
      if outcome==1 and #b==14 and b:byte(6)==1 then
        local epoch,zone=string.unpack("<I4i2",b,8)
        stationClock.sync(epoch,zone,false)
      end
      lastRequest=id
      durable=false
    end
    -- The command and id are committed together. Re-sending a lost ACK
    -- after reconnect must neither run the command nor rewrite its save.
    if durable or persist() then return outcome end

end
ipc.listen("pool",function(topic,b)
  if topic=="clearSubtitle" then shellId,shellResult=nil,nil;core.clearSubtitle();return end
  if source[topic] and #b>=8 and #b<=20 then
    local r=applyCommand(b,source[topic]);if r~=nil then reply(string.char(3)..b:sub(1,4)..string.char(r)) end
  elseif (topic=="page" or topic=="visitorPage" or topic=="shellPage" or topic=="freeShellPage") and #b==1 then
    local i=b:byte()
    if (i>=160 and i<193) or (i>=200 and i<238) then
      local regional=i>=200
      local visitor=regional and topic~="page"
      local kind,start,split=topic=="freeShellPage" and 20 or topic=="shellPage" and 18 or visitor and 16 or regional and 14 or 12,regional and 200 or 160,regional and 214 or 172
      if i==start then
        peerFormat=kind;epoch=(epoch+1)%256;snapshot=core.status()
        local ids,care,extra=core.identities(),core.care(),core.extended()
        detail=(#ids==180 and #care==130 and #extra==49) and (ids:sub(5)..care:sub(9,126)..extra) or ""
        if regional then
          detail=detail..core.zones()
          if visitor then
            detail=detail..core.visitors()
            if kind==16 then snapshot=snapshot:sub(1,130)..string.char(127)..snapshot:sub(132) end
          else snapshot=snapshot:sub(1,130)..string.char(63)..snapshot:sub(132) end
        else snapshot=snapshot:sub(1,130)..string.char(31)..snapshot:sub(132,199) end
      end
      if i<split and #snapshot==(regional and 231 or 199) then
        local page=i-start
        reply(string.char(kind,epoch,page)..snapshot:sub(1+17*page,17+17*page))
      elseif i>=split and #detail==(visitor and 405 or regional and 393 or 343) then
        local page=i-split
        reply(string.char(kind+1,epoch,page)..detail:sub(1+17*page,17+17*page))
      end
      return
    end
    local inventory=i>=128 and i<=155
    if inventory then i=i-28 end
    -- 0.2.0 uses 0..5, 0.2.1 uses 64..71, 0.2.2 uses 72..79.
    if i<6 or (i>=64 and i<88) or (i>=100 and i<110) then
      local kind=inventory and 10 or i>=100 and 8 or i>=80 and 6 or i>=72 and 5 or i>=64 and 4 or 1
      local page=kind>=8 and i-100 or kind==6 and i-80 or kind==5 and i-72 or kind==4 and i-64 or i
      if page==0 then
        peerFormat=kind
        snapshot=core.status()
        epoch=(epoch+1)%256
        detail=kind>=6 and core.identities() or ""
        local care=kind>=8 and core.care() or ""
        if #snapshot==231 then
          snapshot,detail,care=oldCatalog(snapshot,detail,care,kind)
          if kind>=8 then detail=(#detail==180 and #care==130) and (detail:sub(5)..care:sub(9,126)) or "" end
        end
        if #snapshot==135 and kind~=6 then
          local itemMask=kind==4 and 63 or 127
          snapshot=snapshot:sub(1,4)..string.pack("<I4",string.unpack("<I4",snapshot,5)&511)..
                   snapshot:sub(9,124)..string.char(snapshot:byte(125)&itemMask,snapshot:byte(126)&itemMask)..
                   snapshot:sub(127,130)
          if kind==1 then snapshot=legacySnapshot(snapshot)
          elseif kind==5 then snapshot=snapshot..string.char(1) end
        end
      end
      if #snapshot==(kind>=8 and 159 or kind==6 and 135 or kind==5 and 131 or kind==4 and 130 or 100) then
        reply(string.char(kind,epoch,page)..snapshot:sub(17*page+1,17*page+17))
      end
    elseif i>=88 and i<=98 then
      local page=i-88
      if #detail==180 then reply(string.char(7,epoch,page)..detail:sub(5+16*page,20+16*page)) end
    elseif i>=110 and i<=127 then
      local page=i-110
      if #detail==294 then reply(string.char(inventory and 11 or 9,epoch,page)..detail:sub(1+17*page,17+17*page)) end
    elseif i<54 then
      if i==6 then
        -- Freeze newest-first IDs for this pass while new events enter the ring.
        history={}
        for n=0,47 do
          local ev=core.event(n)
          if not ev then break end
          local id,kind=ev:byte(10),ev:byte(12)
          local speciesLimit=peerFormat>=12 and 28 or peerFormat>=8 and 16 or 12
          if (kind==4 and id<(peerFormat>=6 and 12 or 9)) or (kind~=4 and id<speciesLimit) then
            history[#history+1]=ev
          end
        end
      end
      reply(history[i-5] or string.char(0))
    end
  end
end)
local levelPath=dir.."/pool-level.dat"
local levelRoll,levelPitch=0,0
local seenRoll,seenPitch,anglesAt
local levelCheck={state="idle"}
if core.level then
  local saved=file.getcontents(levelPath)
  if type(saved)=="string" and #saved==10 then
    local x,y,z,roll,pitch=string.unpack("<i2i2i2i2i2",saved)
    if core.level(x,y,z)==1 then levelRoll=roll/10;levelPitch=pitch/10 end
  end
end
local function calibrateLevel(action)
  if not (core.level and imu and imu.raw) then return {state="unavailable"} end
  if action=="start" and levelCheck.state~="sampling" then
    levelCheck={state="sampling",started=core.millis(),count=0,x=0,y=0,z=0}
  end
  return {state=levelCheck.state}
end
local function sampleLevel(now,x,y,z,gx,gy,gz)
  local check=levelCheck
  if check.state~="sampling" then return end
  local norm=x*x+y*y+z*z
  if z<2253 or norm<11000000 or norm>24900000 then check.state="moved";return end
  if not check.firstX then
    check.firstX=x;check.firstY=y;check.firstZ=z
    check.firstGx=gx;check.firstGy=gy;check.firstGz=gz
  end
  local dx,dy,dz=x-check.firstX,y-check.firstY,z-check.firstZ
  -- Judge rotation changes relative to the resting gyro offset of this board.
  local spin=math.max(math.abs(gx-check.firstGx),math.abs(gy-check.firstGy),math.abs(gz-check.firstGz))
  if spin>480 or dx*dx+dy*dy+dz*dz>140*140 then check.state="moved";return end
  check.x=check.x+x;check.y=check.y+y;check.z=check.z+z;check.count=check.count+1
  if check.count<12 or ((now-check.started)&0xffffffff)<1200 then return end
  local avgX,avgY,avgZ=check.x//check.count,check.y//check.count,check.z//check.count
  local fresh=anglesAt and ((now-anglesAt)&0xffffffff)<250
  local roll=math.floor((fresh and seenRoll or levelRoll)*10+.5)
  local pitch=math.floor((fresh and seenPitch or levelPitch)*10+.5)
  if not file.putcontents(levelPath,string.pack("<i2i2i2i2i2",avgX,avgY,avgZ,roll,pitch))
      or core.level(avgX,avgY,avgZ)~=1 then
    check.state="error"
    return
  end
  levelRoll=roll/10;levelPitch=pitch/10
  check.state="success"
end
local voice,xz,wake
local mode,clip=nil,nil
local micPeak,micImpulse,rxStarted=nil,0,nil
local clipOffset,writeFailures=1,0
local queuedBytes,lastWrite=0,nil
local bytesPerMs=32 -- 16,000 mono 16-bit samples per second.
local txBuffers,txBufferSamples=8,256
local txHoldMs=txBuffers*txBufferSamples/16+16
local queueTarget,frameReserve=110*bytesPerMs,72*bytesPerMs
local function elapsed(now,thenMs) return (now-thenMs)&0xffffffff end
local function queuedAt(now)
  return lastWrite and math.max(0,queuedBytes-bytesPerMs*elapsed(now,lastWrite)) or 0
end
local function discardClip()
  clip=nil;clipOffset=1;writeFailures=0
  queuedBytes=0;lastWrite=nil
end
local function audioMode(nextMode)
  if mode==nextMode then return true end
  micPeak,micImpulse,rxStarted=nil,0,nil
  if mode then pcall(i2s.stop,0);mode=nil end
  if not nextMode then return true end
  local tx=nextMode=="tx"
  if tx and core.wakeReset then core.wakeReset() end
  local cfg={mode=i2s.MODE_MASTER | (tx and i2s.MODE_TX or i2s.MODE_RX),rate=16000,bits=tx and 16 or 32,channel=i2s.CHANNEL_ONLY_LEFT,format=i2s.FORMAT_I2S,buffer_count=tx and txBuffers or 4,buffer_len=txBufferSamples}
  if tx then cfg.data_out_pin=48 end
  local ok,res,err=pcall(i2s.start,0,cfg)
  if ok and res~=false and not err then
    mode=nextMode
    if not tx and core.noiseImpulse then rxStarted=core.millis() end
    return true
  end
end
if httpd and key then
  local attach=dofile(dir.."/voice.lua")
  voice=attach(core,function()
    discardClip()
    audioMode(nil)
    return audioMode("rx")
  end,function()return (xz and xz.active()) or (wake and wake.listening()) end,
      function()if xz then xz.request(xz.active() and "stop" or "start") end end,
      appId=="pool" and "/pool-voice/" or "/"..appId.."/voice/")
end
local lan,publishGame
local function manageSave(action,payload,newNames)
  if action=="export" then return core.save(),labels.export() end
  local staged=core.stageSave(payload or "")
  if not staged then return nil,"400 Bad Request" end
  local replacement=labels.prepare(newNames)
  if not replacement then core.discardStagedSave();return nil,"400 Bad Request" end
  local raw=json.encode(replacement)
  if #raw>26000 then core.discardStagedSave();return nil,"413 Payload Too Large" end
  local id=string.rep("\0",4)
  if not writeSlot(staged,{},id,2,raw,true) then
    core.discardStagedSave();return nil,"503 Service Unavailable"
  end
  core.commitStagedSave()
  startupOffline,offlineNotice=false,nil
  generation,lastRequest,outcome,receipts,durable=generation+1,id,2,{},true
  shellId,shellResult=nil,nil
  labels.adopt(replacement)
  pendingLabels=raw
  if labels.flush() then pendingLabels=nil end
  return true
end
local showingStatus=false
local function statusPage(show)
  if showingStatus==show then return end
  showingStatus=show
  core.statusPage(show and 1 or 0)
end
if httpd and wifi and wifi.sta then
  xz=dofile(dir.."/xiaozhi.lua")(core,function()
    statusPage(false)
    discardClip();audioMode(nil)
    if core.wakeReset then core.wakeReset() end
    if core.touch then core.touch() end
  end,function()return (voice and voice.busy()) or (wake and wake.listening()) end)
  if core.wakeLoad then
    wake=dofile(dir.."/wake.lua")(core,dir,function()
      return (voice and voice.busy()) or xz.active()
    end,function()
      discardClip()
      if mode=="tx" then audioMode(nil) end
    end)
  end
  labels=core.canName and dofile(dir.."/labels.lua")(core,dir,pendingLabels)
  if core.tank and core.tankProgression and core.enrichment then
    publishGame=dofile(dir.."/mcp/publish.lua")(core,labels,"pool-aquarium-mcp")
  end
  lan=dofile(dir.."/lan.lua")(core,dir,applyCommand,xz.request,calibrateLevel,stationClock,wake,voice and voice.mic,
      labels,labels and core.stageSave and manageSave)
end
local tiltRegistered=core.statusPage and app.on
if tiltRegistered then
  local armed=false
  local direction,since,lastSample=0,0,nil
  local holdMs,startAngle,releaseAngle=1000,18,10
  app.on("imu",function(_,roll,pitch,_,_,_,timestamp)
    if app.exiting() then return end
    seenRoll=roll;seenPitch=pitch;anglesAt=core.millis()
    if levelCheck.state=="sampling" then armed=false;return end
    -- The factory IMU reports front/back on roll in this display orientation.
    local front=levelRoll-roll
    local magnitude,side=math.abs(front),math.abs(pitch-levelPitch)
    if magnitude<=releaseAngle then
      if side<=releaseAngle then armed=true end
      direction=0;lastSample=timestamp
      return
    end
    if not armed then return end
    if magnitude<startAngle or side>=magnitude then
      direction=0;lastSample=timestamp
      return
    end
    local nextDirection=front>0 and 1 or -1
    if direction~=nextDirection or not lastSample or (timestamp-lastSample)&0xffffffff>250 then
      direction=nextDirection;since=timestamp
    end
    lastSample=timestamp
    if (timestamp-since)&0xffffffff<holdMs then return end
    armed=false
    if core.touch then core.touch() end
    if xz and xz.active() then
      xz.request("stop")
    elseif showingStatus then
      if direction<0 then statusPage(false) end
    elseif direction>0 then
      statusPage(true)
    else
      local session=xz and xz.request("wake")
      if not session then
        core.voiceCaption(xz and "麦克风正在使用" or "海螺服务暂不可用")
      elseif not session.active then
        local activation=session.activation
        local needsSetup=activation=="pending" or activation=="code" or activation=="unactivated"
        core.voiceCaption(needsSetup and "请先绑定小智" or "海螺服务暂不可用")
      end
    end
  end)
end
local previous
applyControls=function(enabled)
  if enabled & 1 == 0 and levelCheck.state~="sampling" then previous=nil end
  if enabled & 4 == 0 then discardClip() end
  local voiceRx=(voice and voice.recording) or (wake and (wake.autoWake() or wake.listening()))
  if (mode=="rx" and enabled & 2 == 0 and not voiceRx) or (mode=="tx" and enabled & 4 == 0) then
    audioMode(nil)
  end
end
local peakOf=core.voicePeak or function(raw)
  local peak=0
  for i=1,#raw-3,4 do peak=math.max(peak,math.abs(string.unpack("<i4",raw,i)//65536)) end
  return peak
end
local reportNoise=core.noiseImpulse or core.noise
local function audio(enabled,readMic)
  if not i2s or (voice and voice.recording) or (xz and xz.active()) then
    micPeak,micImpulse=nil,0
    return true
  end
  local testingWake=wake and wake.listening()
  if testingWake or enabled & 2 == 0 then micPeak,micImpulse=nil,0 end
  local monitoring=wake and wake.autoWake() and xz.ready() and not testingWake
  if enabled & 4 ~= 0 and not testingWake then
    local master=sys and sys.getvolume and sys.getvolume() or 25
    if master<=0 then
      core.pcm(0) -- Consume muted cues so they do not play on unmute.
      discardClip()
      if mode=="tx" then audioMode(nil) end
    elseif not clip then
      clip=core.pcm(master)
      clipOffset=1
    end
  end
  if clip then
    for _=1,2 do
      local ok,written,err=false,nil,nil
      local before,lead=core.millis(),0
      if audioMode("tx") then
        before=core.millis()
        lead=queuedAt(before)
        local limit=math.min(#clip-clipOffset+1,queueTarget-lead)
        if limit<2 then return true end
        local chunk=clip:sub(clipOffset,clipOffset+limit-1)
        ok,written,err=pcall(i2s.write,0,chunk)
        local count=0
        -- Firmware 1.213 returns no values on success. Count explicit short writes too.
        if ok and not err and (written==nil or written==true) then count=#chunk
        elseif ok and not err and type(written)=="number" then count=math.min(#chunk,math.max(0,written//1)) end
        if count>0 then
          local after=core.millis()
          clipOffset=clipOffset+count;writeFailures=0
          -- A blocking driver hands off this write to DMA before returning.
          -- While it waits, only the previously queued budget can be consumed.
          queuedBytes=math.min(queueTarget,math.max(0,lead-bytesPerMs*elapsed(after,before))+count)
          lastWrite=after
          if clipOffset>#clip then clip=nil end
          if not clip or count==#chunk or queuedBytes>=12*bytesPerMs then
            return not clip or queuedBytes>=frameReserve
          end
        else
          break
        end
      else break end
    end
    writeFailures=writeFailures+1
    if writeFailures>=3 then
      discardClip();audioMode(nil);return true
    end
    return queuedAt(core.millis())>=frameReserve
  end
  if mode=="tx" then
    if lastWrite and elapsed(core.millis(),lastWrite)<txHoldMs then return true end
    discardClip();audioMode(nil)
  end
  if testingWake or monitoring or enabled & 2 ~= 0 then
    if audioMode("rx") then
      for _=1,2 do
        if not testingWake and not monitoring and not readMic then break end
        local b=i2s.read(0,2560,0)
        if type(b)~="string" or #b<4 then break end
        if testingWake then
          if wake.feed(b) then break end
        else
          local settled=not rxStarted or elapsed(core.millis(),rxStarted)>=220
          if settled and enabled & 2 ~= 0 then
            local peak,impulse=peakOf(b)
            micPeak=math.max(micPeak or 0,peak)
            micImpulse=math.max(micImpulse,impulse or 0)
          end
          if monitoring then
            if settled and core.wakeFeed(b)==1 then
              core.wakeReset()
              xz.request("wake")
              break
            end
          else break end
        end
      end
      if readMic and micPeak then
        reportNoise(micPeak,micImpulse)
        micPeak,micImpulse=nil,0
      end
    end
  else
    audioMode(nil)
  end
  return true
end
local timer=tmr.create()
local openedAt=core.millis()
local idle=false
local lastSense,lastFrame,lastLan,lastMcp,wasInVoice,failedSave
timer:alarm(10,tmr.ALARM_AUTO,function()
  if app.exiting() then
    timer:unregister()
    if core.exitDisplay then core.exitDisplay() end
    if tiltRegistered then app.on("imu",nil) end
    if voice then voice.close() end
    if lan then lan.close() end
    if publishGame then publishGame(true) end
    if xz then xz.close() end
    persist()
    ipc.listen("pool",nil)
    if mode then pcall(i2s.stop,0) end
    return
  end
  if xz then xz.tick() end
  local enabled=core.controls()
  applyControls(enabled)
  local now=core.millis()
  local sensorsDue=not lastSense or elapsed(now,lastSense)>=40
  if sensorsDue then
    lastSense=now
    if (enabled & 1 ~= 0 or levelCheck.state=="sampling") and imu and imu.raw then
      local x,y,z,gx,gy,gz,_,seq=imu.raw()
      if x and y and z and seq~=previous then
        previous=seq
        if enabled & 1 ~= 0 then core.motion3(x,y,z) end
        sampleLevel(now,x,y,z,gx or 0,gy or 0,gz or 0)
      end
    end
    if levelCheck.state=="sampling" and elapsed(now,levelCheck.started)>=2100 then levelCheck.state="unavailable" end
  end
  local ok,ready=pcall(audio,enabled,sensorsDue)
  now=core.millis()
  -- Render a whole frame only after the speaker has enough queued samples.
  local voiceInterval=xz and xz.frameInterval and xz.frameInterval()
  local interval=voiceInterval or (idle and 160 or 40)
  if (not ok or ready) and (not lastFrame or elapsed(now,lastFrame)>=interval) then
    lastFrame=now;idle=core.tick()==1
  end
  if mode~="tx" then
    local inVoice=xz and xz.active()
    if publishGame and (inVoice~=wasInVoice or not lastMcp or elapsed(now,lastMcp)>=2000) then
      lastMcp,wasInVoice=now,inVoice
      publishGame()
    end
    if lan and (not lastLan or elapsed(now,lastLan)>=1000) then lastLan=now;lan.tick();stationClock.tick() end
    if startupOffline then
      local epoch=stationClock.epoch()
      if epoch or elapsed(now,openedAt)>=5000 then
        offlineNotice=core.offlineAward(epoch or 0)
        startupOffline=false
      end
    end
    if (not failedSave or elapsed(now,failedSave)>=2000) and
        (offlineNotice~=nil or core.due()==1) and not persist() then failedSave=now end
  end
end)
