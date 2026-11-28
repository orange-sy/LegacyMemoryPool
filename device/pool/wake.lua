return function(core,dir,busy,releaseAudio)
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
  local function request(action)
    if loaded then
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
    return {state=state}
  end
  local function feed(raw)
    if not listening() then return true end
    if core.wakeFeed(raw)==1 then
      core.wakeReset();state="matched";return true
    end
  end
  return {request=request,listening=listening,feed=feed,available=function()return loaded end}
end
