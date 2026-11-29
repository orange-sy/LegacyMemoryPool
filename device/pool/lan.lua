-- The factory HTTP server serializes handlers on this app's Lua task.
return function(core,dir,command,xiaozhi,calibrateLevel,clock,wake,mic,labels,manageSave)
  local id=dir:match("/([^/]+)$") or "pool"
  local urlBase="/"..id.."/"
  local version=core.collection and "1.0.5" or core.tank and "0.13.0" or "0.12.0"
  local registered,sessions={},{}
  local ip
  local function elapsed(start) return (core.millis()-start)&0xffffffff end
  local function result(status,body)
    return {status=status,type="application/json",body=body or "{}",headers={["Cache-Control"]="no-store"}}
  end
  local function route(method,path,cb)
    local err=httpd.dynamic(method,path,cb)
    assert(not err,tostring(err))
    registered[#registered+1]={method,path}
  end
  local function tick()
    local addr=wifi.sta.getip()
    if type(addr)~="string" or not addr:match("^%d+%.%d+%.%d+%.%d+$") or addr=="0.0.0.0" then addr=false end
    if addr~=ip then
      ip=addr;sessions={}
      if core.statusAddress then core.statusAddress(ip and "http://"..ip.."/" or "") end
    end
  end
  local byteHex={}
  for byte=0,255 do byteHex[string.char(byte)]=string.format("%02x",byte) end
  local function hex(bytes)
    return (bytes:gsub(".",byteHex))
  end
  local function unhex(s)
    return (s:gsub("..",function(h)return string.char(tonumber(h,16))end))
  end
  local function authorized(value)
    for i=#sessions,1,-1 do
      local entry=sessions[i]
      if elapsed(entry.used)>=1800000 then table.remove(sessions,i)
      elseif entry.token==value then entry.used=core.millis();return true end
    end
    return false
  end
  local function post(name,open,cb)
    route(httpd.POST,urlBase.."api/"..name,function(req)
      local parts,n={},0
      local limit=name=="save" and 65536 or 1024
      if req.getbody then
        while true do
          local p=req.getbody()
          if not p or p=="" then break end
          n=n+#p;if n>limit then return result("413 Payload Too Large") end
          parts[#parts+1]=p
        end
      end
      local ok,doc=pcall(json.decode,table.concat(parts))
      if not ok or type(doc)~="table" then return result("400 Bad Request") end
      if not open and not authorized(doc.token) then return result("401 Unauthorized") end
      return cb(doc)
    end)
  end
  local function session(doc)
    if next(doc)~=nil then return result("400 Bad Request") end
    if not ip then return result("503 Service Unavailable") end
    local value=core.sessionToken()
    if type(value)~="string" or #value~=32 or value:find("[^0-9a-f]") then return result("503 Service Unavailable") end
    authorized(false)
    if #sessions==4 then
      local oldest=1
      for i=2,#sessions do if elapsed(sessions[i].used)>elapsed(sessions[oldest].used) then oldest=i end end
      table.remove(sessions,oldest)
    end
    sessions[#sessions+1]={token=value,used=core.millis()}
    return result("200 OK",'{"ok":true,"token":"'..value..'"}')
  end
  local cachedSerial,cachedEvents
  local resetChallenge
  local function backupAction(d)
    if d.action=="export" then
      local data,names=manageSave("export")
      if not data then return result("503 Service Unavailable") end
      return result("200 OK",json.encode({format="legacy-memory-pool-save",version=1,game=hex(data),names=names}))
    end
    if d.action=="prepare-reset" then
      resetChallenge={session=d.token,key=core.sessionToken(),created=core.millis()}
      return result("200 OK",json.encode({challenge=resetChallenge.key}))
    end
    local saved,status
    if d.action=="reset" then
      local challenge=resetChallenge
      if not challenge or challenge.session~=d.token or challenge.key~=d.challenge or
          elapsed(challenge.created)>=120000 or d.confirm~="重置" then return result("409 Conflict") end
      resetChallenge=nil
      saved,status=manageSave("reset")
    elseif d.action=="import" then
      local b=d.backup
      if type(b)~="table" or b.format~="legacy-memory-pool-save" or b.version~=1 or
          type(b.names)~="table" or type(b.game)~="string" or #b.game<32 or #b.game>20000 or
          #b.game%2~=0 or b.game:find("[^0-9a-fA-F]") then return result("400 Bad Request") end
      saved,status=manageSave("import",unhex(b.game),b.names)
    else return result("400 Bad Request") end
    if not saved then return result(status or "503 Service Unavailable") end
    cachedSerial,cachedEvents,resetChallenge=nil,nil,nil
    return result("200 OK",'{"ok":true}')
  end
  local function eventHistory()
    local serial=core.eventSerial and core.eventSerial()
    if serial and serial==cachedSerial then return cachedEvents end
    local events={}
    for i=0,47 do
      local e=core.event(i)
      if not e then break end
      events[#events+1]='"'..hex(e:sub(2))..'"'
    end
    cachedSerial,cachedEvents=serial,table.concat(events,",")
    return cachedEvents
  end
  local function state(d)
    local ids,care=core.identities(),core.care()
    local detail=ids:sub(5)..care:sub(9,126)..core.extended()..core.zones()..core.visitors()
    local tank=core.tank and ',"tank":"'..hex(core.tank())..'"' or ""
    local benthic=core.benthic and ',"benthic":"'..hex(core.benthic())..'"' or ""
    local habitat=core.habitatProfiles and ',"habitatProfiles":"'..hex(core.habitatProfiles())..'"' or ""
    local medals=core.achievements and ',"achievements":'..core.achievements() or ""
    local wall=clock and ',"clock":'..json.encode(clock.status()) or ""
    local play=core.playthings and ',"play":"'..hex(core.playthings())..'"' or ""
    local progression=core.tankProgression and ',"progression":"'..hex(core.tankProgression())..'"' or ""
    local environment=d.enrichment and core.enrichment and ',"enrichment":"'..hex(core.enrichment())..'"' or ""
    local revision=labels and ',"labelRevision":'..labels.status().revision or ""
    return result("200 OK",'{"version":"'..version..'","base":"'..hex(core.status())..'","detail":"'..hex(detail)..'"'..tank..benthic..habitat..medals..wall..play..progression..environment..revision..',"events":['..eventHistory()..']}')
  end
  local function collection(d)
    local function bounded(n,max) return type(n)=="number" and n%1==0 and n>=0 and n<=max end
    if not bounded(d.offset,400) or (d.species~=255 and not bounded(d.species,27)) or
       (d.rarity~=255 and not bounded(d.rarity,3)) or not bounded(d.filters,3) then return result("400 Bad Request") end
    return result("200 OK",'{"page":"'..hex(core.collection(d.offset,d.species,d.rarity,d.filters))..'"}')
  end
  local function transact(d)
    if type(d.id)~="string" or #d.id~=8 or d.id:find("[^0-9a-f]") or
       type(d.op)~="number" or d.op%1~=0 or d.op<0 or d.op>255 or type(d.payload)~="string" or
       #d.payload>(d.op==0x22 and 108 or 24) or #d.payload%2~=0 or d.payload:find("[^0-9a-f]") then return result("400 Bad Request") end
    local payload=unhex(d.payload)
    local frame=string.char(170,d.op,#payload)..payload
    local crc=0
    for i=1,#frame do
      crc=crc~frame:byte(i)
      for _=1,8 do crc=((crc<<1)~((crc&128~=0) and 7 or 0))&255 end
    end
    local receipt=command(unhex(d.id)..frame..string.char(crc),20)
    if receipt==nil then return result("503 Service Unavailable") end
    return result("200 OK",'{"id":"'..d.id..'","ok":'..tostring(receipt==1)..'}')
  end
  local mime={html="text/html; charset=utf-8",css="text/css; charset=utf-8",js="application/javascript; charset=utf-8",json="application/json",png="image/png",svg="image/svg+xml",webp="image/webp",woff2="font/woff2",ico="image/x-icon"}
  local function serve(url,path,contentType)
    route(httpd.GET,url,function()
      local fd=file.open(path,"r")
      if not fd then return result("404 Not Found") end
      return {type=contentType,headers={["Cache-Control"]="no-cache"},getbody=function()
        local part=fd:read(4096)
        if not part or part=="" then fd:close();return nil end
        return part
      end}
    end)
  end
  local function assets(root,prefix)
    for _,e in ipairs(file.listdir(root) or {}) do
      if e.name and e.name:match("^[%w._%-]+$") and e.name:sub(1,1)~="." then
        local pathname,url=root.."/"..e.name,prefix..e.name
        if e.is_dir then assets(pathname,url.."/")
        else
          local kind=mime[e.name:match("%.([a-z0-9]+)$") or ""]
          if kind then
            serve(url,pathname,kind)
            if url==urlBase.."index.html" then serve(urlBase,pathname,kind) end
          end
        end
      end
    end
  end
  local function close()
    for _,r in ipairs(registered) do pcall(httpd.unregister,r[1],r[2]) end
    registered={};sessions={}
  end
  local function start()
    httpd.start({webroot="/sd",auto_index=httpd.INDEX_NONE,max_handlers=256})
    assets(dir.."/web",urlBase)
    local function redirect()
      return {status="302 Found",type="text/plain",body="",headers={Location=urlBase,["Cache-Control"]="no-store"}}
    end
    for _,old in ipairs({"pool","pool-preview"}) do
      if old~=id then
        for _,path in ipairs({"/"..old,"/"..old.."/"}) do
          local ok,err=pcall(httpd.dynamic,httpd.GET,path,redirect)
          if ok and not err then registered[#registered+1]={httpd.GET,path} end
        end
      end
    end
    route(httpd.GET,urlBase.."api/info",function()
      local info={version=version}
      if core.frameStats then
        info.frames,info.renderUs,info.frameUs,info.frameBuffer,info.displayPixels=core.frameStats()
      end
      return result("200 OK",json.encode(info))
    end)
    post("session",true,session)
    post("state",false,state);post("command",false,transact)
    if core.collection then post("collection",false,collection) end
    if manageSave then post("save",false,backupAction) end
    if labels then post("labels",false,function(d)
      local value,status=labels.request(d)
      if not value then return result(status or "400 Bad Request") end
      return result("200 OK",json.encode(value))
    end) end
    post("xiaozhi",false,function(d)
      if not xiaozhi then return result("503 Service Unavailable") end
      local info,err=xiaozhi(d.action)
      if not info then return result(err or "400 Bad Request") end
      if wake then info.wakeEnabled=wake.enabled() end
      return result("200 OK",json.encode(info))
    end)
    post("level",false,function(d)
      if d.action~="start" and d.action~="status" then return result("400 Bad Request") end
      return result("200 OK",json.encode(calibrateLevel and calibrateLevel(d.action) or {state="unavailable"}))
    end)
    if clock then post("clock",false,function(d)
      if d.action~="setup" and d.action~="sync" then return result("400 Bad Request") end
      local info=clock.sync(d.epoch,d.zone,d.action=="setup")
      if not info then return result("400 Bad Request") end
      return result("200 OK",json.encode(info))
    end) end
    if wake then post("wake",false,function(d)
      if d.action~="status" and d.action~="test" and d.action~="stop" and d.action~="set" then
        return result("400 Bad Request")
      end
      local info,err=wake.request(d.action,d.enabled)
      if not info then return result(err) end
      return result("200 OK",json.encode(info))
    end) end
    if mic then post("microphone",false,function(d)
      if d.action~="start" and d.action~="status" and d.action~="audio" and d.action~="cancel" then return result("400 Bad Request") end
      return mic(d.action,d.token)
    end) end
    post("say",false,function(d)
      if type(d.text)~="string" or #d.text<1 or #d.text>120 or not utf8.len(d.text) or d.text:find("%c") or core.say(d.text)~=1 then return result("400 Bad Request") end
      return result("200 OK",'{"ok":true}')
    end)
    tick()
  end
  local ok,err=pcall(start)
  if not ok then close();error(err) end
  return {tick=tick,close=close}
end
