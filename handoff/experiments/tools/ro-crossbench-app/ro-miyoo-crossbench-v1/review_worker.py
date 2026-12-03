#!/usr/bin/env python3
"""Subprocess-bounded, local-only, read-only AI review (no tool calls)."""
import argparse
import json
import time
import urllib.request

p=argparse.ArgumentParser()
p.add_argument('--model',required=True)
p.add_argument('--prompt',required=True)
p.add_argument('--output',required=True)
args=p.parse_args()
start=time.monotonic()
result={'model':args.model, 'decision':'ERROR'}
try:
    with open(args.prompt,encoding='utf-8') as file:
        text=file.read(24000)
    payload={
      'model':args.model,'stream':False,'think':False,
      'options':{'temperature':0,'num_ctx':8192,'num_predict':500},
      'messages':[
        {'role':'system','content':'You are an independent reviewer of actual RO-Miyoo PKG-007 source patches. Never execute tools. Review diff, security and relevant regression. Do not equate green tests with correctness. Return JSON: {"decision":"ACCEPT|REJECT|UNCERTAIN","findings":["..."],"summary":"..."}. No device-success claims.'},
        {'role':'user','content':text}
      ]
    }
    req=urllib.request.Request('http://127.0.0.1:11434/api/chat',
       data=json.dumps(payload).encode('utf-8'),headers={'Content-Type':'application/json'})
    with urllib.request.urlopen(req,timeout=100) as response:
        raw=response.read(500001)
    if len(raw)>500000: raise ValueError('review response too large')
    message=json.loads(raw).get('message',{})
    body=message.get('content','').strip().removeprefix('```json').removesuffix('```').strip()
    try:
        decoded=json.loads(body)
        decision=decoded.get('decision','UNCERTAIN')
        if decision not in ('ACCEPT','REJECT','UNCERTAIN'):decision='UNCERTAIN'
        findings=decoded.get('findings',[])
        result.update({'decision':decision,
          'findings':findings[:12] if isinstance(findings,list) else [str(findings)],
          'summary':str(decoded.get('summary',''))[:1000]})
    except (TypeError,ValueError):
        result.update({'decision':'UNCERTAIN','raw':body[:2500]})
except (OSError,ValueError,TypeError) as e:
    result['error']=f'{type(e).__name__}: {e}'[:400]
finally:
    result['seconds']=round(time.monotonic()-start,2)
    with open(args.output,'w',encoding='utf-8') as file:
        json.dump(result,file,ensure_ascii=False,indent=2)
