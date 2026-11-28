-- Local conch voice bridge shared by the physical-key flow and the web microphone test.
return function(core,startRx,otherBusy,shortPress,routeBase)
  local self={recording=false}
  local routes={}
  local token,state,started,size,testing,browser=nil,nil,0,0,false,false
  local micTestBytes=4*16000*2
  local timer=tmr.create()
  local function now() return core.millis() end
  local function phase(value) state=value;started=now();self.recording=value=="recording" end
  local function reset()
    core.voiceClear();core.voiceNotice("");token=nil;size=0;browser=false;phase(nil)
  end
  local function fail(reason)
    if not browser then reset();return end
    core.voiceClear();core.voiceNotice("");phase(reason)
  end
  local function finish()
    if size<6400 then return false end
    phase("ready");core.voiceNotice(browser and "" or "录音结束，正在辨认。");return true
  end
  local function take()
    if state~="pending" then return end
    if core.voiceBegin()~=1 or not startRx() then
      fail("device-error")
      return
    end
    phase("recording");core.voiceNotice(browser and "麦克风测试 · 收音中" or "收音中，再按上键结束")
  end
  local function tick()
    if not state then return end
    local age=(now()-started)&0xffffffff
    if self.recording then
      local limit=browser and micTestBytes or 256000
      for _=1,4 do
        local ok,raw=pcall(i2s.read,0,8192,0)
        if not ok then
          fail("device-error")
          return
        end
        if type(raw)~="string" or #raw<4 then break end
        local remaining=(limit-size)*2
        if #raw>remaining then raw=raw:sub(1,remaining) end
        size=core.voiceAppend(raw)
        if size>=limit then finish();return end
      end
      if age>=(browser and 5000 or 8000) and not finish() then
        fail("no-samples")
      end
    elseif age>=(state=="pending" and 30000 or state=="ready" and 45000 or 120000) then
      reset()
    end
  end
  local function result(status,body)
    return {status=status,type="application/json",headers={["Cache-Control"]="no-store"},body=body or "{}"}
  end
  local function progress(status)
    return result(status or "200 OK",string.format('{"state":"%s","bytes":%d}',state,size))
  end
  local function wave(session)
    if state~="ready" or size==0 then return result("409 Conflict") end
    local bytes=size
    local header=string.pack("<c4I4c4c4I4I2I2I4I4I2I2c4I4","RIFF",36+bytes,"WAVE","fmt ",16,1,1,16000,32000,2,16,"data",bytes)
    local offset=-1
    phase("sent")
    return {status="200 OK",type="audio/wav",headers={["Cache-Control"]="no-store"},
      getbody=function()
        if token~=session then return nil end
        if offset<0 then offset=0;return header end
        if offset>=bytes then
          if browser then reset() else core.voiceClear() end
          return nil
        end
        local part=core.voiceChunk(offset,math.min(8192,bytes-offset))
        if not part then return nil end
        offset=offset+#part;return part
      end}
  end
  function self.mic(action,session)
    if action=="start" then
      if not (i2s and i2s.read) then return result("503 Service Unavailable") end
      if token then
        if browser and token==session then return progress() end
        return result("409 Conflict")
      end
      if otherBusy and otherBusy() then return result("409 Conflict") end
      token,testing,browser,size=session,true,true,0
      phase("pending");take()
      return progress("202 Accepted")
    end
    if not browser or session~=token then return result("404 Not Found") end
    if action=="status" then return progress() end
    if action=="audio" then return wave(session) end
    if action=="cancel" then reset();return result("200 OK") end
    return result("400 Bad Request")
  end
  local function requestBody(req)
    local body=""
    if req.getbody then
      while true do
        local part=req.getbody()
        if not part or part=="" then break end
        if #body+#part>137 then return end
        body=body..part
      end
    end
    if #body<17 or body:byte(17)~=10 then return end
    local session=body:sub(1,16)
    if session:find("[^0-9a-f]") or session=="0000000000000000" then return end
    return session,body:sub(18)
  end
  local function route(method,suffix,handler)
    local path=(routeBase or "/pool-voice/")..suffix
    local err=httpd.dynamic(method,path,function(req)
      local session,body=requestBody(req)
      if not session then return result("401 Unauthorized") end
      if suffix~="start" and suffix~="test" and session~=token then return result("404 Not Found") end
      if suffix~="reply" and #body>0 then return result("400 Bad Request") end
      return handler(body,session)
    end)
    if err then error(tostring(err)) end
    routes[#routes+1]={method,path}
  end
  local function start()
    httpd.start({webroot="/sd",auto_index=httpd.INDEX_NONE,max_handlers=256})
    local function request(session,diagnostic)
      if otherBusy and otherBusy() then return result("409 Conflict") end
      if not (i2s and i2s.read and key and key.on) then return result("503 Service Unavailable") end
      if token and (token~=session or testing~=diagnostic) then return result("409 Conflict") end
      if not token then
        token=session;size=0;testing=diagnostic;phase("pending")
        core.voiceNotice((testing and "试音 " or "海螺 ")..session:sub(-4):upper().." 按上键录音")
      end
      return progress("202 Accepted")
    end
    route(httpd.POST,"start",function(_,session)return request(session,false)end)
    route(httpd.POST,"test",function(_,session)return request(session,true)end)
    route(httpd.POST,"status",function()return progress()end)
    route(httpd.POST,"stop",function()
      if self.recording and not finish() then return result("409 Conflict") end
      if state~="ready" and state~="sent" then return result("409 Conflict") end
      return progress()
    end)
    route(httpd.POST,"cancel",function()reset();return result("200 OK")end)
    route(httpd.POST,"audio.wav",function(_,session)return wave(session)end)
    route(httpd.POST,"reply",function(body)
      if testing then return result("403 Forbidden") end
      if state~="sent" then return result("409 Conflict") end
      if core.say(body)~=1 then return result("400 Bad Request") end
      reset();return result("200 OK")
    end)
    key.on(key.UP,function(evt)
      if evt==key.SHORT then
        if browser then return end
        if self.recording then finish() elseif state=="pending" then take() elseif not state and shortPress then shortPress() end
      end
    end)
    timer:alarm(20,tmr.ALARM_AUTO,tick)
  end
  function self.busy()return token~=nil end
  function self.close()
    pcall(function()timer:unregister()end)
    for _,r in ipairs(routes) do pcall(httpd.unregister,r[1],r[2]) end
    reset()
  end
  local ok=pcall(start)
  if not ok then self.close();return nil end
  return self
end
