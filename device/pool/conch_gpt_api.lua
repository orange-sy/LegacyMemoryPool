-- OpenAI-compatible audio Chat Completions, or transcription, chat and synthesis.
return function(core,cert,localRoute)
  local answerPrompt="你是鱼缸里的神奇海螺。听懂用户的问题后，直接用一两句自然、简短的中文回答。跳过开头的「神奇海螺」，不要复述用户的话，也不要转写或朗读录音。没有听清问题时，请说「没听清问题，能再说一遍吗？」。说话像面对面聊天，语速正常，语气温和。"
  local textPrompt="你是鱼缸里的神奇海螺。用一句自然、简短的中文直接回答问题，需要时补一句。跳过唤醒词，先说结论，不复述、不加开场白。问题不清楚时请对方再说一遍。"
  local function speech(config,text)
    local body={model=config.tts,input=text,voice=config.voice,response_format="wav"}
    if config.tts:match("^gpt%-4o%-mini%-tts") then
      body.instructions="用自然的普通话像和朋友聊天，语速适中，轻声起句，句中按意思停顿。"
    end
    return body
  end
  local function decode(raw)
    if type(raw)~="string" or #raw>2800000 then return end
    local ok,value=pcall(json.decode,raw)
    if ok and type(value)=="table" then return value end
  end
  local function message(doc)
    local first=doc and type(doc.choices)=="table" and doc.choices[1]
    if type(first)=="table" and type(first.message)=="table" then return first.message end
  end
  local function sender(config,alive,complete)
    local suffix="chat/completions"
    local base=config.endpoint:sub(1,-#suffix-1)
    local routed=localRoute and localRoute.endpoint==config.endpoint
    return function(path,mime,body,callback)
      if not alive() then return end
      if routed then path=localRoute.base..path:sub(#base+1) end
      local options={headers={["Content-Type"]=mime,["User-Agent"]="LegacyMemoryPool",
                              Authorization="Bearer "..config.key},
        timeout=30000,max_redirects=0,cert=routed and localRoute.cert or cert}
      local ok,ret=pcall(http.post,path,options,body,function(code,response)
        if not alive() then return end
        if type(code)~="number" or code<200 or code>=300 then
          local reason=routed and code==422 and response=="no-speech" and "no-speech" or
            type(code)=="number" and code>=400 and "HTTP "..code or
            type(response)=="string" and response:find("ESP_ERR_HTTP_CONNECT",1,true) and "connect" or "network"
          complete(nil,nil,reason)
          return
        end
        local passed=pcall(callback,response)
        if not passed and alive() then complete(nil,nil,"response") end
      end)
      if (not ok or ret==false) and alive() then complete(nil,nil,"network") end
    end
  end
  local api={}
  function api.ask(config,wav,alive,complete)
    local post=sender(config,alive,complete)
    local suffix="chat/completions"
    local base=config.endpoint:sub(1,-#suffix-1)
    local fastText=config.model:match("^gpt%-4%.1%-mini")
    local function chat(user,params,callback)
      params.model=config.model
      params.stream=false
      params.messages={{role="system",content=config.mode=="text" and textPrompt or answerPrompt},{role="user",content=user}}
      if config.mode=="text" and fastText then params.max_completion_tokens=96 end
      post(config.endpoint,"application/json",json.encode(params),function(raw)
        local msg=message(decode(raw))
        if not msg then complete(nil,nil,"response");return end
        callback(msg)
      end)
    end
    if config.mode=="audio" then
      local encoded=core.voiceBase64(wav)
      if not encoded then complete(nil,nil,"memory");return end
      chat({{type="input_audio",input_audio={data=encoded,format="wav"}}},
           {modalities={"text","audio"},audio={voice=config.voice,format="wav"}},function(msg)
        local audio=msg.audio
        if type(audio)~="table" or type(audio.data)~="string" then complete(nil,nil,"no-audio");return end
        complete(audio.data,audio.transcript or msg.content)
      end)
    elseif localRoute and localRoute.cascade and localRoute.endpoint==config.endpoint then
      local encoded=core.voiceBase64(wav)
      if not encoded then complete(nil,nil,"memory");return end
      local chat={model=config.model,stream=false,messages={{role="system",content=textPrompt}}}
      if fastText then chat.max_completion_tokens=96 end
      post(base.."conch-cascade","application/json",json.encode({
        wav=encoded,stt=config.stt,chat=chat,speech=speech(config,""),
      }),function(packet)
        if type(packet)~="string" or #packet<47 then complete(nil,nil,"response");return end
        local length=string.unpack("<I2",packet)
        if length<1 or length>2048 or #packet<length+46 then complete(nil,nil,"response");return end
        complete(packet:sub(length+3),packet:sub(3,length+2),nil,true)
      end)
    else
      local boundary="HoloCubic-"..core.sessionToken()
      local form="--"..boundary.."\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\n"..
        config.stt.."\r\n--"..boundary.."\r\nContent-Disposition: form-data; name=\"file\"; filename=\"conch.wav\"\r\n"..
        "Content-Type: audio/wav\r\n\r\n"..wav.."\r\n--"..boundary.."--\r\n"
      post(base.."audio/transcriptions","multipart/form-data; boundary="..boundary,form,function(raw)
        local doc=decode(raw)
        if not doc or type(doc.text)~="string" or not doc.text:find("%S") then complete(nil,nil,"no-speech");return end
        chat(doc.text,{},function(msg)
          if type(msg.content)~="string" or not msg.content:find("%S") or #msg.content>2048 then
            complete(nil,nil,"response");return
          end
          post(base.."audio/speech","application/json",json.encode(speech(config,msg.content)),function(audio)
            if type(audio)~="string" then complete(nil,nil,"no-audio");return end
            -- The voice playback decoder accepts either a WAV string or Chat Completions base64.
            complete(audio,msg.content,nil,true)
          end)
        end)
      end)
    end
  end
  function api.ack(config,alive,complete)
    local post=sender(config,alive,complete)
    if config.mode=="text" then
      local base=config.endpoint:sub(1,-#"chat/completions"-1)
      post(base.."audio/speech","application/json",json.encode(speech(config,config.ack)),
        function(wav) complete(wav,config.ack,nil,true) end)
    else
      post(config.endpoint,"application/json",json.encode({
        model=config.model,stream=false,modalities={"text","audio"},audio={voice=config.voice,format="wav"},
        messages={{role="system",content="像和朋友打招呼一样，用自然、温和的普通话读出提示语，不添加其他话。"},
                  {role="user",content=config.ack}},
      }),function(raw)
        local msg=message(decode(raw))
        local audio=msg and msg.audio
        if type(audio)~="table" or type(audio.data)~="string" then complete(nil,nil,"no-audio");return end
        complete(audio.data,config.ack)
      end)
    end
  end
  return api
end
