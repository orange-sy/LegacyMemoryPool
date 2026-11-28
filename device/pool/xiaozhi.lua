-- The factory service runs in standby with the aquarium. A conversation takes
-- over aquarium audio only after an explicit request.
return function(core,audioOff,otherBusy)
  local id,reply="xiaozhi-service","pool-xiaozhi"
  local active,owned,waitStart,spoke=false,false,false,false
  local state,role,text,activation="idle","","",""
  local began,startRequested=0,nil
  local subscribed,suspended=false,false
  local lastSync,lastSnapshot,statusAt,lastLine,lastUser,lineAt
  local connecting=false
  local response=""
  local startAction="start"
  local function running()
    for _,n in ipairs(ipc.endpoints()) do if n==id then return true end end
    return false
  end
  local function send(topic,doc)
    local ok,sent=pcall(ipc.send,id,topic,json.encode(doc))
    return ok and sent==true
  end
  local function installed()
    return file.exists("/sd/apps/xiaozhi-service/app.info")==true
  end
  local function enable()
    if running() then return true end
    if not installed() then state="not-installed";return false end
    local now=core.millis()
    if startRequested and ((now-startRequested)&0xffffffff)<4000 then return true end
    local ok,started=pcall(app.start_service,id)
    if not ok or not started then state="start-failed";return false end
    owned=true;startRequested=now
    state="starting"
    return true
  end

  local function settle()
    if active and not waitStart and running() then
      send("control",{action="stop"})
    end
    active,waitStart,spoke,connecting=false,false,false,false
    core.voiceView(0)
  end
  local function show(line)
    core.voiceBubble(line)
  end
  local function fail(reason,notice)
    settle()
    state=reason
    show(notice)
  end
  local function start()
    local sent=send("control",{action=startAction,value=startAction=="wake" and "神奇海螺" or nil})
    if sent then
      waitStart=false
    else
      fail("start-failed","海螺服务暂不可用")
    end
  end
  local function blocksActivation()
    return activation=="pending" or activation=="code" or activation=="unactivated"
  end
  local function ready()
    return subscribed and statusAt~=nil and ((core.millis()-statusAt)&0xffffffff)<5500
      and not suspended and not active and state=="idle" and not blocksActivation()
  end
  ipc.listen(reply,function(topic,raw)
    if topic~="snapshot" then return end
    local ok,d=pcall(json.decode,raw)
    if not ok or type(d)~="table" or d.service~=id then return end
    statusAt=core.millis()
    state=tostring(d.state or "unknown");activation=tostring(d.activation_status or "")
    suspended=d.audio_suspended==true
    if not active then return end
    if state=="listening" and not suspended then
      if startAction=="wake" and not d.waiting_reply and core.storyWake then core.storyWake() end
      core.voiceView(d.waiting_reply and 3 or 2)
    elseif state=="speaking" then
      core.voiceView(4)
    end
    local previousRole=role
    role=tostring(d.role or "")
    local line=type(d.text)=="string" and d.text or ""
    if role=="user" and line~="" and (previousRole~="user" or line~=lastUser) then
      lastUser=line;response="";lastLine=nil
      text=line;lineAt=core.millis()
      core.voiceQuestion(line:gsub("%c"," "))
      show("")
    elseif role=="assistant" and line~="" and line~=lastLine then
      lastLine=line
      response=response..line:gsub("%c"," ")
      text=response;lineAt=core.millis()
      show(response)
    end
    if blocksActivation() then settle()
    elseif waitStart and state=="idle" and not suspended then
      start()
    elseif state=="connecting" then connecting=true
    elseif state=="listening" or state=="speaking" then spoke=true
    elseif state=="idle" then
      if spoke then settle()
      elseif connecting then fail("connection-failed","海螺连接失败") end
    end
  end)
  local function info()
    return {installed=installed(),running=running(),active=active,state=state,role=role,
      text=lineAt and ((core.millis()-lineAt)&0xffffffff)<3000 and text or "",activation=activation}
  end
  local function request(action)
    if action=="status" then return info() end
    if action=="stop" then settle();state="idle";return info() end
    if action~="start" and action~="wake" then return nil,"400 Bad Request" end
    if active then return info() end
    if otherBusy() then return nil,"409 Conflict" end
    if not enable() then return info() end
    if blocksActivation() then return info() end
    local immediate=ready()
    audioOff();role,text,response,lastLine,lastUser,lineAt="","","",nil,nil,nil
    startAction=action
    active,waitStart,spoke=true,true,false;began=core.millis()
    core.voiceView(1)
    if immediate then start() end
    return info()
  end
  local function tick()
    local now=core.millis()
    if lastSync and ((now-lastSync)&0xffffffff)<220 then return end
    lastSync=now
    local serviceUp=running()
    if not serviceUp then subscribed=false;statusAt=nil end
    if active then
      local age=(now-began)&0xffffffff
      if not serviceUp and not waitStart then
        fail("start-failed","海螺服务暂不可用")
        return
      end
      if age>=120000 or (not spoke and age>=15000) then
        fail("timeout","海螺连接超时")
        return
      end
    elseif state=="starting" and not serviceUp and startRequested and
        ((core.millis()-startRequested)&0xffffffff)>=15000 then
      state="start-failed"
    end
    if serviceUp and not subscribed then
      subscribed=send("subscribe",{reply_to=reply})
    elseif serviceUp and (waitStart or not lastSnapshot or ((now-lastSnapshot)&0xffffffff)>=3000) then
      lastSnapshot=now;send("snapshot",{reply_to=reply})
    end
  end
  enable()
  return {request=request,tick=tick,active=function()return active end,ready=ready,
    frameInterval=function()if active then return 80 end end,
    close=function()
      settle()
      if subscribed and running() then send("unsubscribe",{reply_to=reply}) end
      ipc.listen(reply,nil)
      if owned then pcall(app.stop_service,id) end
    end}
end
