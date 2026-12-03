#!/usr/bin/env python3
"""Bounded process + model-health primitives adapted from validated G14 runner."""
from __future__ import annotations

import json
import os
import selectors
import signal
import subprocess
import time
import urllib.request

IMAGE = 'ro-g14-verifier:step1'
SERVER = 'http://127.0.0.1:8091'


def group_run(cmd, cwd=None, timeout=600, log_limit=3*1024*1024, env=None, input_bytes=None):
    p = subprocess.Popen(cmd, cwd=cwd, env=env,
        stdin=subprocess.PIPE if input_bytes is not None else subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
        start_new_session=True, bufsize=0)
    if input_bytes is not None:
        p.stdin.write(input_bytes)
        p.stdin.close()
    started=time.monotonic()
    sel=selectors.DefaultSelector()
    sel.register(p.stdout,selectors.EVENT_READ)
    buf=bytearray()
    reason=None
    try:
        while sel.get_map():
            if time.monotonic()-started>timeout:
                reason='HARD_TIMEOUT';break
            ready=sel.select(timeout=.3)
            if not ready:
                continue
            for key,_ in ready:
                chunk=os.read(key.fd,65536)
                if not chunk:
                    sel.unregister(key.fileobj)
                    continue
                if len(buf)+len(chunk)>log_limit:
                    reason='LOG_LIMIT';break
                buf.extend(chunk)
            if reason:
                break
        if reason:
            try:
                os.killpg(p.pid,signal.SIGTERM)
            except ProcessLookupError:
                pass
            try:
                p.wait(timeout=2)
            except subprocess.TimeoutExpired:
                pass
            try:
                os.killpg(p.pid,signal.SIGKILL)
            except ProcessLookupError:
                pass
        try:
            rc=p.wait(timeout=5)
        except subprocess.TimeoutExpired:
            try:
                os.killpg(p.pid,signal.SIGKILL)
            except ProcessLookupError:
                pass
            rc=p.wait(timeout=5)
            reason=reason or 'PROCESS_TIMEOUT'
        return rc,(buf.decode('utf-8','replace')+('\nINFRA: '+reason if reason else '')),reason
    finally:
        sel.close()
        p.stdout.close()
        if p.poll() is None:
            try:
                os.killpg(p.pid,signal.SIGKILL)
            except ProcessLookupError:
                pass
            p.wait(timeout=5)


def health(alias):
    opener=urllib.request.build_opener(urllib.request.ProxyHandler({}))
    with opener.open(SERVER+'/health',timeout=12) as res:
        if json.load(res).get('status')!='ok':
            raise RuntimeError('llama-server not healthy')
    with opener.open(SERVER+'/v1/models',timeout=12) as res:
        models=[d.get('id') for d in json.load(res).get('data',[])]
    if alias not in models:
        raise RuntimeError(f'expected server alias {alias}, got {models}')
    with opener.open(SERVER+'/props',timeout=12) as res:
        props=json.load(res)
    ctx=props.get('default_generation_settings',{}).get('n_ctx')
    if not isinstance(ctx,int) or ctx<16384:
        raise RuntimeError(f'model context too small: {ctx}')
    return ctx
