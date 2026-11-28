-- Installed in Xiaozhi's MCP plugin directory. Reads a bounded local IPC snapshot.
local endpoint="pool-aquarium-mcp"
local base="/sd/apps/pool-collection/mcp/"
local reference,snapshot,received
local ranks={"N","R","SR","UR"}
local zones={"栈区浅滩","堆区深渊","缓存珊瑚礁","零页虚空"}
local variants={"原色","暖色","冷色"}
local forms={"字符","轮廓","全息像素"}
local breeds={"巡游","觅食","受惊","互动","休息","离开"}
local traits={"领游","大胆","合群","好奇"}
local tools={
  {
    name="self.aquarium.get_status",
    description="读取当前 HoloCubic 遗忘内存池鱼缸的真实数据。回答目前有几条鱼、鱼儿状态、环境、仓库、图鉴发现、研究、余额等与玩家进度有关的问题时，先调用本工具。",
    inputSchema={type="object",properties={section={type="string",enum={"overview","fish","habitat","progress","all"},description="概览、个体、环境、进度或全部。默认概览。"}},additionalProperties=false},
    annotations={readOnlyHint=true,destructiveHint=false,openWorldHint=false},
  },
  {
    name="self.aquarium.get_guide",
    description="获取遗忘内存池的官方游戏设定和实装玩法。当玩家问世界观、怎么照料、收养、布置、研究、赚钱、鱼的来历与习性或观赏事件时，读取对应专题。需要贴合玩家情况时再调用 get_status。",
    inputSchema={type="object",properties={
      topic={type="string",enum={"overview","world","care","collection","habitat","research","economy","events","species"},description="要查的设定或玩法专题。默认 overview。"},
      species={type="string",description="species 专题可传图鉴物种全名。不传时列出物种索引。"},
    },additionalProperties=false},
    annotations={readOnlyHint=true,destructiveHint=false,openWorldHint=false},
  },
}

local function load_reference()
  for _,dir in ipairs({base,"/sd/apps/pool/mcp/"}) do
    local raw=file.getcontents(dir.."reference.json")
    if type(raw)=="string" then
      local ok,data=pcall(sjson.decode,raw)
      if ok and type(data)=="table" then return data end
    end
  end
end

local function init()
  reference=load_reference()
  ipc.listen(endpoint,function(topic,raw)
    if topic=="close" then snapshot,received=nil,nil;return end
    if topic~="state" or type(raw)~="string" or #raw>1024 then return end
    local ok,data=pcall(sjson.decode,raw)
    if ok and type(data)=="table" and type(data.a)=="table" and type(data.e)=="table" and type(data.f)=="table" then
      snapshot,received=data,millis()
    end
  end)
end

local function fish_entry(row,index)
  local species=reference and reference.species[row[3]+1]
  local name=species and species.name or ("图鉴 #"..(row[3]+1))
  local custom=index and index[tostring(row[1])]
  local state=breeds[row[18]+1] or "巡游"
  if row[18]==0 and row[6]<23 then state="饥饿"
  elseif row[18]==0 and row[6]>=65 and row[7]>=35 then state="愉悦" end
  return {
    name=custom or name,species=name,kind=row[1]<5 and "注册鱼" or "来访鱼",slot=row[1]%5+1,
    rarity=species and ranks[species.rarity+1] or nil,variant=variants[(row[4]&3)+1],
    shiny=row[4]&4~=0,growth=row[5],satiety=row[6],affinity=row[7],
    trait=traits[row[8]],state=state,ready_to_adopt=row[9]&4~=0,starred=row[9]&8~=0,
    activity=row[10],boldness=row[11],sociality=row[12],curiosity=row[13],
    habitat_fit=row[14],local_temperature_c=row[15],local_comfort=row[16],local_quiet=row[17],
  }
end

local function status(args)
  local section=args.section or "overview"
  if section~="overview" and section~="fish" and section~="habitat" and section~="progress" and section~="all" then
    return false,"未知的状态专题。"
  end
  if not snapshot or ((millis()-received)&0xffffffff)>6500 then
    return false,"设备当前没有有效的鱼缸快照。请打开遗忘内存池后再查询。"
  end
  local a,e=snapshot.a,snapshot.e
  local out={tank_name=snapshot.t~="" and snapshot.t or "遗忘内存池"}
  if section=="overview" or section=="all" then
    out.resident_fish,out.visitor_fish,out.total_fish=a[4],a[5],a[4]+a[5]
    out.resident_capacity,out.visitor_capacity=a[6],a[7]
    out.night=a[3]~=0
    out.observation_mode=forms[a[2]] or "跟随科技"
  end
  if section=="fish" or section=="all" then
    out.fish={}
    for i,row in ipairs(snapshot.f) do out.fish[i]=fish_entry(row,snapshot.n) end
  end
  if section=="habitat" or section=="all" then
    out.environment={temperature_c=e[1]/10,comfort=e[2],quiet=e[3],light=e[4]/10,
      power_used=e[5],power_limit=e[6],equipment_slots=e[7],observation_bonus_percent=e[8]}
    out.suite_bonus_percent={}
    for i,name in ipairs(zones) do out.suite_bonus_percent[name]=e[11+i] end
    if reference then
      out.decor={ground=reference.decor[e[9]+1],reef=reference.decor[e[10]+1],plants=reference.decor[e[11]+1]}
    end
  end
  if section=="progress" or section=="all" then
    out.progress={samples=a[1],singularity_shards=a[10],samples_per_minute=a[12]/100,discovered_species=a[11],
      total_species=reference and #reference.species or 28,stored_fish=a[9],storage_capacity=a[8],
      auto_mark_active=a[16]~=0,fertilizer_stock=a[17],unlocked_research={}}
    if reference then
      for group,mask in ipairs({a[13],a[14],a[15]}) do
        for bit,label in ipairs(reference.research[group]) do
          if mask&(1<<(bit-1))~=0 then table.insert(out.progress.unlocked_research,label) end
        end
      end
    end
  end
  return out
end

local function guide(args)
  if not reference then return false,"设备上的游戏设定资料暂时不可读。" end
  local topic=args.topic or "overview"
  if topic=="species" then
    if not args.species or args.species=="" then
      local names={}
      for i,fish in ipairs(reference.species) do names[i]=fish.name end
      return {species=names,usage="传入物种全名可查询习性、外观、稀有度和背景。"}
    end
    if type(args.species)~="string" then return false,"species 应为图鉴物种全名。" end
    for _,fish in ipairs(reference.species) do
      if fish.name==args.species then
        return {name=fish.name,rarity=ranks[fish.rarity+1],origin=zones[fish.region+1],
          frequency=reference.frequencies[fish.affinity+1],features=fish.cue,habit=fish.habit,story=fish.story}
      end
    end
    return false,"未找到该物种。可先读取 species 专题的物种索引。"
  end
  local document=reference.guide[topic]
  if not document then return false,"未知的游戏设定专题。" end
  return {game="遗忘内存池",topic=topic,details=document}
end

return {init=init,tools=tools,handlers={
  ["self.aquarium.get_status"]=status,
  ["self.aquarium.get_guide"]=guide,
}}
