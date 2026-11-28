-- Run from the source root with Lua 5.3+. Capture production timer bytes at
-- the peripheral boundary. The mock never touches a microphone or a speaker.
local tick,command,mode
local flags,master=6,50
local ms,queuedUntil,underruns=0,0,0
local clipBytes=11600
local startDelay=0
local attempts,writes,heard,sequence=0,{},"",0
local pending,shortWrites=nil,false
local core={
  controls=function()return flags end,
  command=function(s)flags=s:byte();return 1 end,
  millis=function()return ms end,
  tick=function()ms=ms+52;return 0 end, due=function()return 0 end,
  pcm=function(gain)local p=pending;pending=nil;if gain>0 then return p end end,
  save=function()return string.rep("s",16)end,saved=function()end,noise=function()end
}
local ioDriver={
  MODE_MASTER=4,MODE_TX=2,MODE_RX=1,CHANNEL_ONLY_LEFT=0,FORMAT_I2S=0,
  start=function(_,c)
    assert(not mode);mode=c.mode
    if mode==6 then
      assert(c.rate==16000 and c.bits==16 and c.buffer_count==8 and c.data_out_pin==48)
      queuedUntil=0
    end
  end,
  stop=function()mode=nil end,
  read=function()return "" end,
  write=function(_,bytes)
    local function accept(count)
      if queuedUntil>0 and ms>queuedUntil and #heard<clipBytes then underruns=underruns+1 end
      queuedUntil=math.max(queuedUntil,ms)+count/32
      heard=heard..bytes:sub(1,count)
    end
    assert(mode==6 and #bytes>0 and #bytes%2==0)
    attempts=attempts+1
    if attempts==1 then ms=ms+startDelay end
    if shortWrites then
      if attempts==1 then return false end
      if attempts==2 then return nil,"busy" end
      if attempts==3 then accept(212);return 212 end
    end
    accept(#bytes);writes[#writes+1]=#bytes
    -- Successful calls on the target firmware return no values.
  end
}
local env={
  require=function()return core end,sys={getvolume=function()return master end},
  app={current=function()return {entry="/sd/apps/pool/main.lua"}end,exiting=function()return false end},
  file={getcontents=function()end,putcontents=function()return true end},
  ipc={listen=function(_,cb)command=cb end,send=function()end},i2s=ioDriver,
  tmr={create=function()return {alarm=function(_,_,_,cb)tick=cb end}end}
}
assert(loadfile("device/pool/main.lua","t",setmetatable(env,{__index=_G})))()
local function settings(value)
  sequence=sequence+1;command("cmd",string.pack("<I4Bxxx",sequence,value))
end
local callback=tick
tick=function()ms=ms+10;callback()end
local function ticks(n)for _=1,n do tick()end end
local bytes={}
for i=1,clipBytes//2 do bytes[i]=string.pack("<i2",(37*i)%32767)end
local clip=table.concat(bytes)
tick();assert(mode==5)
for _,setting in ipairs({{false,0},{true,0},{false,64}})do
  local partial=setting[1]
  startDelay=setting[2]
  shortWrites=partial;attempts=0;heard="";writes={};pending=clip;underruns=0
  local guard=0;while #heard<#clip and guard<70 do tick();guard=guard+1 end
  assert(mode==6 and #heard==#clip and underruns==0)
  ticks(2);assert(mode==6);ticks(22)
  assert(mode==5 and heard==clip,"dropped/duplicated PCM for partial="..tostring(partial).." captured="..#heard)
  print("11600 PCM bytes delivered in order with 52ms renders; retry fixture="..tostring(partial)..", writes attempted="..attempts)
end
shortWrites=false;startDelay=0;heard="";pending=clip;tick();assert(#heard>0 and #heard<#clip)
local head=heard;settings(2);ticks(8);assert(mode==5 and heard==head)
settings(6);ticks(8);assert(heard==head)
master=0;pending=clip;ticks(8);assert(heard==head and mode==5)
master=50;ticks(8);assert(heard==head)
print("Application mute and volume-zero discard queued PCM; input capture resumes.")
