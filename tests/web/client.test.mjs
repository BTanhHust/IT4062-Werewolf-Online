import {test} from 'node:test';
import assert from 'node:assert/strict';
import {Link,GameError} from '../../web/assets/js/link.js';
import {roster,parseState,skillFor,canPick,parseChat} from '../../web/assets/js/play.js';

test('stable account IDs, online flags and revealed roles',()=>{
  const names=roster('OK ROSTER 9007199254740993:Lan 1:Anh');
  const s=parseState('OK STATE 5 DAY_VOTE 3 9007199254740993:1:0 1:0:1',names);
  assert.deepEqual(s.players,[
    {id:'9007199254740993',name:'Lan',alive:true,online:false},
    {id:'1',name:'Anh',alive:false,online:true}
  ]);
  assert.equal(roster('OK REVEAL 9007199254740993:WOLF 1:GUARD').get(s.players[0].id),'WOLF');
});
test('night skills, voting and hunter exception',()=>{
  const actions={WOLF:'WOLF_TARGET',SEER:'SEER_CHECK',GUARD:'GUARD_TARGET',
    WITCH:'',VILLAGER:'',HUNTER:''};
  for(const [role,cmd] of Object.entries(actions)){
    assert.equal(skillFor('NIGHT','ACTIONS',role,true),cmd);
    assert.equal(skillFor('NIGHT','ACTIONS',role,false),'');
    assert.equal(skillFor('DAY_VOTE','DAY_VOTE',role,true),'VOTE');
    assert.equal(skillFor('DAY_DISCUSSION','DAY_DISCUSSION',role,true),'');
    assert.equal(skillFor('DAY_VOTE','DAY_VOTE',role,false),'');
  }
  assert.equal(skillFor('NIGHT','WITCH','WITCH',true),'WITCH_POISON');
  assert.equal(skillFor('NIGHT','HUNTER','HUNTER',false),'HUNTER_SHOT');
  assert.equal(skillFor('DAY_HUNTER','DAY_HUNTER','HUNTER',false),'HUNTER_SHOT');
  assert.equal(skillFor('DAY_HUNTER','DAY_HUNTER','HUNTER',true),'');
});
test('target filters',()=>{
  const me={id:'1',alive:true}, other={id:'2',alive:true};
  assert.ok(canPick('GUARD_TARGET',me,'1',[]));
  for(const action of ['VOTE','SEER_CHECK','WITCH_POISON'])
    assert.equal(canPick(action,me,'1',[]),false);
  assert.equal(canPick('WOLF_TARGET',other,'1',['1','2']),false);
  assert.ok(canPick('WOLF_TARGET',other,'1',['1']));
  assert.equal(canPick('VOTE',{...other,alive:false},'1',[]),false);
});
test('UTF-8 chat preserves spaces and large sequence numbers',()=>{
  assert.equal(parseChat('OK EMPTY'),null);
  assert.deepEqual(parseChat('OK MESSAGE 9007199254740993 4 7 Làng  ơi!'),{
    seq:'9007199254740993',round:'4',id:'7',text:'Làng  ơi!'
  });
});
test('ordered replies, errors, byte budget and pending disconnect',async t=>{
  const old=globalThis.WebSocket;
  t.after(()=>{globalThis.WebSocket=old;});
  globalThis.WebSocket=class {
    readyState=1;
    sent=[];
    send(line){this.sent.push(line);}
    close(){this.readyState=3;this.onclose();}
  };
  let closed=false;
  const link=new Link('ws://test',()=>{closed=true;});
  const a=link.command('PING'), b=link.command('STATE');
  assert.deepEqual(link.socket.sent,['PING','STATE']);
  link.socket.onmessage({data:'OK PONG'});
  link.socket.onmessage({data:'ERR GAME_NOT_STARTED'});
  assert.equal(await a,'OK PONG');
  await assert.rejects(b,e=>e instanceof GameError && e.message==='GAME_NOT_STARTED');
  for(const msg of ['CHAT một\nQUIT','é'.repeat(513),'CHAT \x7f'])
    await assert.rejects(link.command(msg),/INVALID_ARGUMENTS/);
  const c=link.command('ROLE');
  link.socket.close();
  await assert.rejects(c,/DISCONNECTED/);
  assert.equal(closed,true);
  await assert.rejects(link.command('PING'),/DISCONNECTED/);
});

import {parseBallot,voteReport,seerReport,stepAction,targetable} from '../../web/assets/js/play.js';

test('seer action, private result, stage change and next night',()=>{
  assert.equal(stepAction('NIGHT','ACTIONS','SEER',true,true,false),'SEER_CHECK');
  assert.equal(stepAction('NIGHT','ACTIONS','SEER',true,true,true),'');
  assert.equal(stepAction('NIGHT','WITCH','SEER',true,true,false),'');
  assert.equal(seerReport('Lan',1,'OK SEER WOLF'),'Đêm 1 · Lan là Sói.');
  assert.equal(seerReport('Anh',2,'OK SEER VILLAGE'),'Đêm 2 · Anh không phải Sói.');
  assert.throws(()=>seerReport('Lan',2,'ERR NOT_ALIVE'));
});
test('discussion, ballot and night permissions',()=>{
  assert.equal(stepAction('DAY_DISCUSSION','DAY_DISCUSSION','SEER',true,true,false),'SUSPECT');
  assert.equal(stepAction('DAY_DISCUSSION','DAY_DISCUSSION','SEER',true,false,false),'');
  assert.equal(stepAction('DAY_VOTE','DAY_VOTE','SEER',true,true,false),'VOTE');
  assert.equal(stepAction('DAY_VOTE','DAY_VOTE','WOLF',false,true,false),'');
  assert.equal(stepAction('NIGHT','WITCH','WITCH',true,true,false,['9','1','0']),'');
  assert.equal(stepAction('NIGHT','WITCH','WITCH',true,true,false,['0','0','1']),'WITCH_POISON');
  const g={action:'GUARD_TARGET',guard:'2',guardRound:1,me:'1',team:[],round:'2'};
  assert.equal(targetable(g,{id:'2',alive:true}),false);
  assert.ok(targetable({...g,round:'3'},{id:'2',alive:true}));
  assert.ok(targetable(g,{id:'1',alive:true}));
});
test('public summary separates live progress from the last closed vote',()=>{
  const names=roster('OK ROSTER 1:Alice 9007199254740993:An.bot');
  const open=parseBallot('OK BALLOT 5 6 9007199254740993 0 0');
  assert.equal(open.mine,'9007199254740993');
  assert.equal(open.cast,5);
  assert.equal(open.eligible,6);
  assert.equal(voteReport(open,names),'');
  assert.match(voteReport(parseBallot('OK BALLOT 0 0 0 1 0'),names),/Không có phiếu/);
  assert.match(voteReport(parseBallot('OK BALLOT 0 0 0 2 0 1:2 9007199254740993:2'),names),/Hòa phiếu/);
  const report=voteReport(parseBallot('OK BALLOT 3 4 1 3 9007199254740993 1:1 9007199254740993:3'),names);
  assert.match(report,/Ngày 3 — An.bot bị loại/);
  assert.match(report,/An.bot · 3 phiếu.*Alice · 1 phiếu/);
});
