-- Only the endpoint and options go to SD. The digest binds them to the
-- credential in the firmware's single device-wide NVS record.
return function(dir,credentials)
  local prefix="pool-gpt:"
  local path=dir.."/.conch-profile-"
  local mask=0xffffffff
  local constants={
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2,
  }
  local function ror(x,n) return ((x<<(32-n)) | (x>>n)) & mask end
  local function profileId(raw)
    local h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}
    local data=raw.."\128"..string.rep("\0",(55-#raw)%64)..string.pack(">I4I4",0,#raw*8)
    local w={}
    for k=1,#data,64 do
      local offset=k
      for i=1,16 do w[i],offset=string.unpack(">I4",data,offset) end
      for i=17,64 do
        local a,b=w[i-15],w[i-2]
        w[i]=(w[i-16]+(ror(a,7)~ror(a,18)~(a>>3))+w[i-7]+(ror(b,17)~ror(b,19)~(b>>10)))&mask
      end
      local a,b,c,d,e,f,g,j=table.unpack(h)
      for i=1,64 do
        local t1=(j+(ror(e,6)~ror(e,11)~ror(e,25))+((e&f)~((~e)&g))+constants[i]+w[i])&mask
        local t2=((ror(a,2)~ror(a,13)~ror(a,22))+((a&b)~(a&c)~(b&c)))&mask
        a,b,c,d,e,f,g,j=(t1+t2)&mask,a,b,c,(d+t1)&mask,e,f,g
      end
      local v={a,b,c,d,e,f,g,j}
      for i=1,8 do h[i]=(h[i]+v[i])&mask end
    end
    local digest=string.format("%08x%08x%08x%08x%08x%08x%08x",table.unpack(h))
    return digest:sub(1,54)
  end
  local function current()
    if not credentials or not credentials.get or not credentials.set or not credentials.clear then
      return nil,"storage-unavailable"
    end
    local ok,record,err=pcall(credentials.get)
    if not ok or err then return nil,"storage-failed" end
    if not record then return nil end
    local id=type(record.device_id)=="string" and record.device_id
    if not id or id:sub(1,#prefix)~=prefix or #id~=#prefix+54 or id:sub(#prefix+1):find("[^0-9a-f]") then
      return nil,"storage-in-use"
    end
    return record,id:sub(#prefix+1)
  end
  local function readProfile(id)
    if not id then return end
    local ok,raw=pcall(file.getcontents,path..id)
    if ok and type(raw)=="string" and #raw<=1536 then return raw end
  end
  local function load()
    local record,id=current()
    if not record then return nil,id end
    local raw=readProfile(id)
    if not raw or profileId(raw)~=id then return nil,"profile-invalid" end
    local ok,config=pcall(json.decode,raw)
    if not ok or type(config)~="table" then return nil,"profile-invalid" end
    config.key=record.device_key
    return config
  end
  local function save(config)
    local record,previous=current()
    if not record and previous then return nil,previous end
    local raw=json.encode({endpoint=config.endpoint,model=config.model,mode=config.mode,voice=config.voice,
                           stt=config.stt,tts=config.tts,ack=config.ack,flow=config.flow})
    local id=profileId(raw)
    local filename=path..id
    if readProfile(id)~=raw then
      local ok,written=pcall(file.putcontents,filename,raw)
      if not ok or not written or readProfile(id)~=raw then return nil,"storage-failed" end
    end
    local ok,saved=pcall(credentials.set,{device_id=prefix..id,device_key=config.key})
    if not ok or not saved then return nil,"storage-failed" end
    if previous and id~=previous then pcall(file.remove,path..previous) end
    return true
  end
  local function clear()
    local record,id=current()
    if not record then return id==nil or nil,id end
    local ok,cleared=pcall(credentials.clear)
    if not ok or not cleared then return nil,"storage-failed" end
    pcall(file.remove,path..id)
    return true
  end
  return {load=load,save=save,clear=clear}
end
