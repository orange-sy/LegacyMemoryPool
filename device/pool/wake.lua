return function(core,dir,busy,releaseAudio)
  local setting=dir.."/pool-wake-enabled.txt"
  local enabled=file.getcontents(setting)~="0"
  local model=file.getcontents(dir.."/wake.bin")
  local loaded=i2s and i2s.read and type(model)=="string" and core.wakeLoad(model)==1
  local state=loaded and "ready" or "unavailable"
  local began=0
  local function listening()
    if state=="listening" then
      if busy() then state="busy"
      elseif ((core.millis()-began)&0xffffffff)>=18000 then state="missed" end
      if state~="listening" then core.wakeReset() end
    end
    return state=="listening"
  end
  local function request(action,value)
    if action=="set" then
      if type(value)~="boolean" then return nil,"400 Bad Request" end
      if value~=enabled then
        if not file.putcontents(setting,value and "1" or "0") then return nil,"503 Service Unavailable" end
        enabled=value
        if loaded and state~="listening" then core.wakeReset() end
      end
    elseif loaded then
      if action=="test" and state~="listening" then
        if busy() then state="busy"
        else
          core.wakeReset()
          releaseAudio()
          state,began="listening",core.millis()
        end
      elseif action=="stop" then
        core.wakeReset();state="ready"
      end
      listening()
    end
    return {state=state,enabled=enabled}
  end
  local function feed(raw)
    if not listening() then return true end
    if core.wakeFeed(raw)==1 then
      core.wakeReset();state="matched";return true
    end
  end
  return {request=request,listening=listening,feed=feed,enabled=function()return enabled end,
    autoWake=function()return loaded and enabled end}
end
