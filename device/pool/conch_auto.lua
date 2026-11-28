return function(core,provider,defaultAck,storage,localEndpoint)
  local config,state,lastError=nil,"unconfigured",""
  local storageError
  local generation=0
  local recent,bytes,head,count={},0,1,0
  local began,lastVoice,noise,recorded=0,0,550,0
  local question,spoken=false,0
  local customAck,customRaw,ackState=nil,false,"default"
  local playback,caption,playMs,nextLine,played= nil,nil,0,0,0
  local captionUntil
  local bubbleMs=3000
  local prefixLimit=115200 -- 1.8 seconds of 16 kHz 32-bit microphone input.
  local prefixSlots=384 -- At most two reads per 10 ms timer interval.
  -- Factory Lua omits the standard utf8 library on some firmware builds.
  local function utfCount(text)
    local count,from=0,1
    while from<=#text do
      local first=text:byte(from)
      local n=first<128 and 1 or first>=194 and first<=223 and 2 or
        first>=224 and first<=239 and 3 or first>=240 and first<=244 and 4
      if not n or from+n-1>#text then return nil end
      for i=1,n-1 do
        local trailing=text:byte(from+i)
        if trailing<128 or trailing>191 or
          (i==1 and ((first==224 and trailing<160) or (first==237 and trailing>=160) or
                     (first==240 and trailing<144) or (first==244 and trailing>=144))) then return nil end
      end
      from=from+n;count=count+1
    end
    return count
  end
  local function elapsed(now,thenMs) return (now-thenMs)&0xffffffff end
  local function playing() return state=="speaking" or state=="acknowledging" end
  local function active() return playing() or state=="listening" or state=="requesting" end
  local function monitoring() return config~=nil and (state=="ready" or state=="listening") end
  local function resetHistory()
    if count~=0 then recent={};bytes,head,count=0,1,0 end
    core.wakeReset()
  end
  local function showCaption(text)
    local shown=core.voiceCaption(text)
    captionUntil=shown>0 and ((core.millis()+bubbleMs)&0xffffffff) or nil
    return shown
  end
  local function setReady()
    state=config and "ready" or "unconfigured"
    playback=nil;caption=nil
    showCaption("")
  end
  local function stop()
    generation=generation+1
    if state=="listening" then core.voiceClear() end
    resetHistory()
    setReady()
  end
  local function failed(reason)
    lastError=reason
    stop()
    showCaption(reason=="timeout" and "海螺回复超时" or
      reason=="no-speech" and "海螺没听清" or "海螺连接失败")
  end
  local function line(now)
    if not caption or caption=="" then return end
    local n=showCaption(caption)
    if n<1 then caption=nil;return end
    local count=utfCount(caption:sub(1,n)) or 1
    local remaining=utfCount(caption) or count
    caption=caption:sub(n+1):gsub("^%s+","")
    local left=math.max(0,playMs-elapsed(now,played))
    nextLine=(now+math.max(625,(left*count/remaining)//1))&0xffffffff
  end
  local function safeCaption(text)
    if type(text)~="string" then return "" end
    text=text:gsub("[%z\1-\31]"," "):sub(1,1024)
    while #text>0 and not utfCount(text) do text=text:sub(1,-2) end
    return text
  end
  local function submit()
    local wav=core.voiceWave()
    core.voiceClear()
    if not wav then failed("memory");return end
    state,began="requesting",core.millis()
    showCaption("海螺正在想")
    local id=generation
    local function alive()return generation==id and state=="requesting" end
    local function done(audio,text,err,raw)
      if not alive() then return end
      if err then failed(err);return end
      local master=sys and sys.getvolume and sys.getvolume() or 25
      local pcm=core.voiceReply(audio,master,raw and 1 or 0)
      if not pcm then failed("audio");return end
      state,playback,caption,playMs="speaking",pcm,safeCaption(text),#pcm//32
      if caption=="" then showCaption("") end
    end
    local ok=pcall(provider.ask,config,wav,alive,done)
    if not ok and alive() then failed("request") end
  end
  local function listen(now,recentSpeech)
    if core.voiceBegin()~=1 then failed("memory");return false end
    state,began,lastVoice="listening",now,now
    question,spoken=recentSpeech,0
    recorded=0
    showCaption("海螺在听")
    return true
  end
  local function acknowledge()
    local master=sys and sys.getvolume and sys.getvolume() or 25
    local audio,prompt=defaultAck,"我在"
    local raw=true
    if customAck then audio,raw,prompt=customAck,customRaw,config.ack end
    local pcm=audio and core.voiceReply(audio,master,raw and 1 or 0)
    core.voiceClear()
    if not pcm then listen(core.millis(),false);return end
    state,playback,caption,playMs="acknowledging",pcm,prompt,#pcm//32
  end
  local function feed(raw)
    if not monitoring() then return end
    local now=core.millis()
    local power=core.voiceLevel(raw)
    local gate=math.max(1400,noise*3.5)
    if state=="ready" then
      local adjust=power<noise and .16 or .014
      noise=noise+(power-noise)*adjust
      if config.flow=="continuous" and #raw<=prefixLimit then
        while count==prefixSlots or bytes+#raw>prefixLimit do
          bytes=bytes-#recent[head];recent[head]=nil
          head=head%prefixSlots+1;count=count-1
        end
        recent[(head-1+count)%prefixSlots+1]=raw
        bytes,count=bytes+#raw,count+1
      end
      if core.wakeFeed(raw)~=1 then return end
      lastError=""
      if config.flow=="prompt" then
        resetHistory()
        acknowledge()
        return
      end
      if not listen(now,true) then return end
      for i=0,count-1 do recorded=core.voiceAppend(recent[(head-1+i)%prefixSlots+1]) end
      resetHistory();lastError=""
      return
    end
    recorded=core.voiceAppend(raw)
    if power>=gate and (question or elapsed(now,began)>=160) then
      lastVoice=now
      spoken=spoken+#raw//64
      if spoken>=60 then question=true end
    end
    if question and (recorded>=256000 or elapsed(now,lastVoice)>=880 or elapsed(now,began)>=7000) then
      submit()
    elseif elapsed(now,began)>=7500 then
      stop()
    end
  end
  local function tick()
    local now=core.millis()
    if state=="requesting" and elapsed(now,began)>=(config.mode=="text" and 75000 or 44000) then failed("timeout")
    elseif state=="listening" and elapsed(now,began)>=8000 then
      if question and recorded>0 then submit() else stop() end
    elseif playing() and not playback and caption and caption~="" and elapsed(now,nextLine)<0x80000000 then
      line(now)
    end
    if captionUntil and elapsed(now,captionUntil)<0x80000000 then showCaption("") end
  end
  local function take()
    if not playback then return end
    local pcm=playback;playback=nil;played=core.millis()
    line(played)
    return pcm
  end
  local function finish()
    if not playing() then return end
    if state=="acknowledging" then
      playback=nil;caption=nil
      listen(core.millis(),false)
    else
      state="ready";caption=nil
      resetHistory()
    end
  end
  local function valid(value,limit)
    return type(value)=="string" and #value>0 and #value<=limit and not value:find("[%z\1-\32\127]")
  end
  local function status()
    return {enabled=config~=nil,state=state,error=lastError,
      localRoute=config~=nil and config.endpoint==localEndpoint,
      storageError=storageError,endpoint=config and config.endpoint or "",
      model=config and config.model or "",mode=config and config.mode or "",
      voice=config and config.voice or "",stt=config and config.stt or "",tts=config and config.tts or "",
      ack=config and config.ack or "我在",ackState=ackState,flow=config and config.flow or "prompt"}
  end
  local ackGeneration=0
  local function ackText(value)
    local ack=type(value)=="string" and value or ""
    if #ack>72 or not utfCount(ack) or ack:find("%c") then return nil end
    return ack:find("%S") and ack or "我在"
  end
  local function updateAck(ack)
    ackGeneration=ackGeneration+1
    config.ack=ack
    customAck=nil;ackState="default"
    if ack=="我在" then return end
    local applied,id=config,ackGeneration
    ackState="preparing"
    local function alive()return config==applied and id==ackGeneration and ackState=="preparing" end
    local function done(data,_,err,raw)
      if not alive() then return end
      if err or type(data)~="string" or #data>260000 or not core.voiceReply(data,0,raw and 1 or 0) then
        ackState="fallback"
      else customAck,customRaw,ackState=data,raw,"custom" end
    end
    if not pcall(provider.ack,config,alive,done) and alive() then ackState="fallback" end
  end
  local badRequest="400 Bad Request"
  local function normalize(d,key)
    if not valid(d.endpoint,360) or
       not d.endpoint:match("^https://[%w.:%-]+/[%w%-%._/]+$") or
       not d.endpoint:match("/chat/completions$") then return nil,"invalid-endpoint" end
    if type(key)~="string" or key=="" then return nil,"missing-key" end
    if not valid(key,256) then return nil,"invalid-key" end
    if not valid(d.model,96) then return nil,"invalid-model" end
    local ack=ackText(d.ack)
    local flow=d.flow or "prompt"
    if not ack then return nil,"invalid-ack" end
    if not valid(d.voice,40) or (flow~="prompt" and flow~="continuous") or
       (d.mode~="audio" and d.mode~="text") or
       (d.mode=="text" and (not valid(d.stt,64) or not valid(d.tts,64))) then return nil,"invalid-options" end
    return {endpoint=d.endpoint,model=d.model,key=key,voice=d.voice,mode=d.mode,
            stt=d.mode=="text" and d.stt or nil,tts=d.mode=="text" and d.tts or nil,ack=ack,flow=flow}
  end
  local function install(nextConfig)
    config=nextConfig
    storageError=nil
    stop();lastError=""
    updateAck(config.ack)
  end
  local function request(d)
    if d.action=="status" then return status() end
    if d.action=="stop" then stop();lastError="";return status() end
    if d.action=="disable" then
      local ok,reason=storage.clear()
      if not ok then return nil,"503 Service Unavailable",reason end
      config=nil;customAck=nil;ackState="default";storageError=nil
      stop();lastError="";return status()
    end
    if d.action=="ack" then
      local ack=ackText(d.ack)
      if not config or not ack then return nil,badRequest,"invalid-ack" end
      local updated={}
      for k,v in pairs(config) do updated[k]=v end
      updated.ack=ack
      local ok,reason=storage.save(updated)
      if not ok then return nil,"503 Service Unavailable",reason end
      config=updated
      updateAck(ack)
      return status()
    end
    if d.action~="apply" then return nil,badRequest end
    local key=d.key
    if (key==nil or key=="") and config and d.endpoint==config.endpoint then key=config.key end
    local nextConfig,reason=normalize(d,key)
    if not nextConfig then return nil,badRequest,reason end
    local ok,saveError=storage.save(nextConfig)
    if not ok then return nil,"503 Service Unavailable",saveError end
    install(nextConfig)
    return status()
  end
  local saved,loadError=storage.load()
  if saved then
    local restored=normalize(saved,saved.key)
    if restored then install(restored) else storageError="profile-invalid" end
  else storageError=loadError end
  return {tick=tick,feed=feed,monitoring=monitoring,active=active,playing=playing,take=take,
          finish=finish,request=request,reset=resetHistory,close=stop}
end
