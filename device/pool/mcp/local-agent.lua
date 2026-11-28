-- Xiaozhi stages questions here. The paired PC can retrieve only voice-confirmed tasks.
local names={codex="Codex",dsh="DSH",workbuddy="WorkBuddy"}
local function normalize(text)
  local result=(text or ""):lower():gsub("[%s%p]","")
  for _,mark in ipairs({"。","，","、","！","？","：","；","「","」","“","”","《","》"}) do
    result=result:gsub(mark,"")
  end
  return result
end

local tools={
  {
    name="self.local_agent.prepare",
    description="为用户明确指定的本机应用拟定一条自然语言任务。先调用本工具，再逐字读出返回的 readback，让用户另说「确认执行」。工具仅拟稿，无权执行。用户修改目标或内容时重新拟稿。只在用户要委派任务时使用。",
    inputSchema={type="object",properties={
      app={type="string",enum={"codex","dsh","workbuddy"},description="用户明确指定的目标应用。"},
      task={type="string",description="完整、简短的任务描述，最多 360 UTF-8 字节。"},
    },required={"app","task"},additionalProperties=false},
    annotations={readOnlyHint=false,destructiveHint=false,openWorldHint=false},
  },
  {
    name="self.local_agent.status",
    description="查询电脑桥接是否在线、已启用的应用、最近一条语音任务的状态。用户说「确认执行」后仅查状态，实际转发由设备独立判断。",
    inputSchema={type="object",properties={},additionalProperties=false},
    annotations={readOnlyHint=true,destructiveHint=false,openWorldHint=false},
  },
}

local function new(key,clock,foreground)
  if type(key)~="string" or #key~=64 or not key:match("^%x+$") then return end
  local pending,job,last,heard,beat,apps,peer,busy
  local serial=0
  local function elapsed(at) return (clock()-at)&0xffffffff end
  local function connected() return beat~=nil and elapsed(beat)<10000 end
  local function clear_staging()
    pending,heard=nil,nil
  end
  local function expire()
    if pending and elapsed(pending.at)>=30000 then pending=nil;last="确认已超时" end
    if job and elapsed(job.at)>=60000 then job=nil;last="电脑领取已超时" end
  end
  local function status()
    expire()
    local targets={}
    if connected() then
      for _,id in ipairs({"codex","dsh","workbuddy"}) do
        if apps[id] then targets[#targets+1]=names[id] end
      end
    end
    return {online=connected(),apps=targets,state=last or "暂无任务"}
  end
  local function prepare(args)
    expire()
    local target,task=args.app,args.task
    if not foreground() or not connected() then return false,"电脑桥接未连接。请开启鱼缸和电脑端桥接。" end
    if type(target)~="string" or not apps[target] then return false,"目标应用未在电脑桥接中启用。" end
    if job or busy then return false,"电脑还在处理上一条任务。" end
    if pending then return false,"已有待确认任务。请复述原任务并等待确认或取消。" end
    if not heard or elapsed(heard)>=30000 then return false,"请让用户先亲口说明任务。" end
    if type(task)~="string" or #task>360 or task:find("%c") or #normalize(task)==0 or
        normalize(task):find("确认执行",1,true) then
      return false,"请用简短的一行自然语言描述任务。"
    end
    pending={app=target,task=task,at=clock(),reply=""}
    heard=nil
    last="等待复述和确认"
    return {state=last,readback="交给"..names[target].."的任务是："..task.."。请说确认执行。"}
  end
  local function voice(event,text)
    expire()
    if event=="end" or not foreground() then clear_staging();return end
    if event=="heard" then
      local words=normalize(text)
      if words=="确认执行" then
        if pending and pending.reviewed and connected() and apps[pending.app] and not job and not busy then
          serial=serial+1
          job={id=peer.."-"..clock().."-"..serial,app=pending.app,task=pending.task,at=clock()}
          pending=nil
          last="已确认，等待电脑领取"
        end
        heard=nil
      elseif words=="取消" or words=="取消命令" or words=="取消执行" then
        pending,heard=nil,nil
        last="已取消"
      elseif words~="" then
        pending=nil
        heard=clock()
      end
    elseif pending and event=="assistant" then
      if #pending.reply<1500 then pending.reply=pending.reply..text end
    elseif pending and event=="review-end" then
      local reply=normalize(pending.reply)
      local review=normalize("交给"..names[pending.app].."的任务是："..pending.task.."。请说确认执行。")
      pending.reviewed=reply:find(review,1,true)~=nil
      pending.reply=""
      if pending.reviewed then last="请说确认执行或取消" end
    end
  end
  local function poll(doc)
    if type(doc)~="table" or doc.key~=key then return end
    if type(doc.peer)~="string" or #doc.peer~=24 or not doc.peer:match("^%x+$") then return end
    expire()
    if peer and peer~=doc.peer and connected() then return end
    if peer~=doc.peer then clear_staging();job=nil end
    local enabled={}
    if type(doc.apps)=="table" then
      for id in pairs(names) do if doc.apps[id]==true then enabled[id]=true end end
    end
    peer,beat,apps,busy=doc.peer,clock(),enabled,doc.busy==true
    if job and job.id==doc.ack then
      job=nil
      local outcomes={done="电脑已处理",submitted="已交给目标应用",failed="电脑执行失败",duplicate="电脑已领取，请查看电脑"}
      last=outcomes[doc.result] or "已交给电脑"
    elseif job and not enabled[job.app] then
      job=nil;last="目标应用已关闭"
    end
    return {ok=true,job=job}
  end
  return {prepare=prepare,status=status,voice=voice,poll=poll}
end

local function prepare(args,ctx)
  if not ctx or not ctx.pool_agent then return false,"请先在电脑设置配对桥接。" end
  return ctx.pool_agent.prepare(args)
end
local function status(_,ctx)
  if not ctx or not ctx.pool_agent then return {online=false,state="未设置电脑桥接"} end
  return ctx.pool_agent.status()
end
return {new=new,tools=tools,handlers={["self.local_agent.prepare"]=prepare,["self.local_agent.status"]=status}}
