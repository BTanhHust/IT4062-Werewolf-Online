export function roster(reply) {
  return new Map(reply.split(' ').slice(2).map(entry => entry.split(':')));
}
export function parseState(reply, names) {
  const [, , room, phase, round, ...seats] = reply.split(' ');
  const players = seats.map(seat => {
    const [id,alive,online] = seat.split(':');
    return {id,name:names.get(id),alive:alive==='1',online:online==='1'};
  });
  return {room,phase,round,players};
}
export function skillFor(phase,step,role,alive) {
  if (phase==='DAY_HUNTER' || (phase==='NIGHT' && step==='HUNTER'))
    return role==='HUNTER' && !alive ? 'HUNTER_SHOT' : '';
  if (!alive) return '';
  if (phase==='DAY_VOTE') return 'VOTE';
  if (phase!=='NIGHT') return '';
  if (step==='WITCH') return role==='WITCH'?'WITCH_POISON':'';
  if (step!=='ACTIONS') return '';
  return {SEER:'SEER_CHECK',GUARD:'GUARD_TARGET',WOLF:'WOLF_TARGET'}[role] || '';
}
export function canPick(action, target, mine, team) {
  return Boolean(action && target.alive && (target.id!==mine || action==='GUARD_TARGET')
    && !(action==='WOLF_TARGET' && team.includes(target.id)));
}
export function parseChat(reply) {
  const match=/^OK MESSAGE (\d+) (\d+) (\d+) (.*)$/u.exec(reply);
  if (!match) return null;
  const [,seq,round,id,text]=match;
  return {seq,round,id,text};
}

// The server returns only the caller's open choice. Counts by target
// refer exclusively to the previous closed day, even during a new vote.
export function parseBallot(reply) {
  const [, , cast, eligible, mine, day, out, ...totals] = reply.split(' ');
  return {cast:Number(cast), eligible:Number(eligible), mine, day, out,
    totals:totals.map(token=>token.split(':')).sort((a,b)=>Number(b[1])-Number(a[1]))};
}
export function voteReport(ballot,names) {
  if (!ballot || ballot.day==='0') return '';
  const {day,out,totals}=ballot;
  const result=out!=='0'?names.get(out)+' bị loại':
    totals.length?'Hòa phiếu, không ai bị loại':'Không có phiếu, không ai bị loại';
  const counts=totals.map(([id,n])=>`${names.get(id)} · ${n} phiếu`);
  return [`Ngày ${day} — ${result}`,counts.join('   /   ')].filter(Boolean).join('\n');
}
export function seerReport(name,round,reply) {
  if(!['OK SEER WOLF','OK SEER VILLAGE'].includes(reply)) throw new Error('Invalid SEER reply');
  return `Đêm ${round} · ${name} ${reply==='OK SEER WOLF'?'là Sói':'không phải Sói'}.`;
}
export function targetable(g,p) {
  return canPick(g.action,p,g.me,g.team) &&
    !(g.action==='GUARD_TARGET' && g.guardRound===Number(g.round)-1 && g.guard===p.id);
}
export function stepAction(phase,step,role,alive,solo,seen,witch) {
  if(phase==='DAY_DISCUSSION' && solo && alive) return 'SUSPECT';
  const action=skillFor(phase,step,role,alive);
  if(action==='SEER_CHECK' && seen) return '';
  if(action==='WITCH_POISON' && witch?.[2]==='0') return '';
  return action;
}
