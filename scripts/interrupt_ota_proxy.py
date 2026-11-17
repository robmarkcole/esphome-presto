#!/usr/bin/env python3
"""Cut one OTA TCP connection after a bounded upload prefix; bind loopback only."""
import argparse
import asyncio
from datetime import datetime,timezone
import json
from pathlib import Path

async def run(args):
    result={'started_utc':datetime.now(timezone.utc).isoformat(),'cut_after_bytes':args.cut_after,'forwarded_upload_bytes':0,'cut':False}
    done=asyncio.Event()
    async def accept(reader,writer):
        remote_writer=None
        try:
            remote_reader,remote_writer=await asyncio.open_connection(args.target,args.target_port)
            async def up():
                while data:=await reader.read(4096):
                    remaining=args.cut_after-result['forwarded_upload_bytes']
                    if remaining<=0:break
                    data=data[:remaining];remote_writer.write(data);await remote_writer.drain()
                    result['forwarded_upload_bytes']+=len(data)
                    if result['forwarded_upload_bytes']>=args.cut_after:
                        result['cut']=True;break
            async def down():
                while data:=await remote_reader.read(4096):writer.write(data);await writer.drain()
            tasks=[asyncio.create_task(up()),asyncio.create_task(down())]
            finished,pending=await asyncio.wait(tasks,return_when=asyncio.FIRST_COMPLETED)
            for task in pending:task.cancel()
            await asyncio.gather(*tasks,return_exceptions=True)
        except Exception as error:result['error']=str(error)
        finally:
            writer.close()
            if remote_writer:remote_writer.close()
            result['finished_utc']=datetime.now(timezone.utc).isoformat()
            args.output.write_text(json.dumps(result,indent=2)+'\n');done.set()
    server=await asyncio.start_server(accept,'127.0.0.1',args.listen_port)
    print('Loopback OTA interruption proxy ready',flush=True)
    async with server:await asyncio.wait_for(done.wait(),180)
    if not result['cut']:raise RuntimeError('Connection ended before the planned cut')
    print(json.dumps(result),flush=True)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('target');p.add_argument('--target-port',type=int,default=2040)
    p.add_argument('--listen-port',type=int,default=2040);p.add_argument('--cut-after',type=int,default=98304);p.add_argument('--output',type=Path,required=True)
    args=p.parse_args()
    if args.cut_after<16384:p.error('Use enough bytes to reach staging writes')
    asyncio.run(run(args))

if __name__=='__main__':main()
