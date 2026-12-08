"use strict";
const el = id => document.getElementById(id);
const video = el("preview"), overlay = el("overlay");
const key = "battery-inspection-report-v1";
let stream, generation = 0, facing = "environment", request, token = "", frames = 0;
let captures = {}, complete = false, piece = 1, expiry;
let history = [];
try {
  const previous = JSON.parse(sessionStorage.getItem(key));
  if (previous) { piece = previous.piece + 1; history = previous.history || []; }
} catch {}
function clean() {
  generation++;
  request?.abort();
  clearTimeout(expiry);
  stream?.getTracks().forEach(track => track.stop());
  stream = null;
  video.srcObject = null;
  overlay.getContext("2d").clearRect(0, 0, overlay.width, overlay.height);
  token = ""; frames = 0; captures = {}; complete = false;
  el("start").disabled = false;
  el("swap").disabled = el("stop").disabled = el("next").disabled = true;
  el("status").textContent = "等待检测";
  el("pulse").textContent = "摄像头已停止";
}
function draw(canvas, boxes, outlines = []) {
  const ctx = canvas.getContext("2d");
  ctx.lineWidth = 3;
  ctx.font = "15px sans-serif";
  boxes.forEach(([name,x,y,w,h], i) => {
    ctx.lineWidth = i ? 2 : 3;
    ctx.strokeStyle = ctx.fillStyle = i ? "#f5222d" : "#26bfff";
    const path = outlines[i-1];
    if (i && path?.points.length) {
      ctx.beginPath();
      const [first, ...rest] = path.points;
      ctx.moveTo(first[0], first[1]);
      for (const [px, py] of rest) ctx.lineTo(px, py);
      if (path.closed) ctx.closePath();
      ctx.stroke();
    } else {
      ctx.strokeRect(x,y,w,h);
    }
    ctx.fillText(i ? String(i) : name, x, Math.max(16,y-3));
  });
}
async function openCamera(switching = false) {
  const oldId = stream?.getVideoTracks()[0]?.getSettings().deviceId;
  const desired = switching && facing === "environment" ? "user" : "environment";
  clean();
  const version = generation;
  el("start").disabled = true;
  el("pulse").textContent = "正在打开镜头…";
  let incoming;
  try {
    const media = navigator.mediaDevices;
    if (!media?.getUserMedia) throw Error("请用支持摄像头的浏览器通过 HTTPS 打开");
    const acquire = constraints => media.getUserMedia({audio:false, video:constraints});
    try {
      incoming = await acquire({facingMode:switching ? {exact:desired} : {ideal:desired}});
    } catch (error) {
      if (!switching || !["OverconstrainedError","NotFoundError"].includes(error.name)) throw error;
    }
    if (switching && (!incoming || (oldId && incoming.getVideoTracks()[0].getSettings().deviceId === oldId))) {
      incoming?.getTracks().forEach(t => t.stop());
      const other = (await media.enumerateDevices()).find(d => d.kind === "videoinput" && d.deviceId && d.deviceId !== oldId);
      if (!other || !oldId) throw Error("未找到可切换的镜头");
      incoming = await acquire({deviceId:{exact:other.deviceId}});
    }
    if (version !== generation) { incoming.getTracks().forEach(t => t.stop()); return; }
    stream = incoming;
    facing = stream.getVideoTracks()[0].getSettings().facingMode || desired;
    video.srcObject = stream;
    await video.play();
    if (version !== generation) return;
    el("stop").disabled = el("swap").disabled = el("next").disabled = false;
    stream.getVideoTracks()[0].onended = () => { if (generation === version) clean(); };
    el("pulse").textContent = "镜头已开启，等待第一帧检测";
    loop(version);
  } catch (error) {
    incoming?.getTracks().forEach(t => t.stop());
    if (version !== generation) return;
    clean();
    el("pulse").textContent = "打开镜头失败：" + error.message;
  }
}
async function loop(version) {
  if (generation !== version || complete || !stream) return;
  let timer;
  try {
    if (!video.videoWidth || video.readyState < 2) return;
    const canvas = document.createElement("canvas");
    const scale = Math.min(1,800 / Math.max(video.videoWidth,video.videoHeight));
    canvas.width = Math.round(video.videoWidth*scale);
    canvas.height = Math.round(video.videoHeight*scale);
    canvas.getContext("2d").drawImage(video,0,0,canvas.width,canvas.height);
    const blob = await new Promise(resolve => canvas.toBlob(resolve,"image/jpeg",0.82));
    if (generation !== version) return;
    if (!blob) throw Error("无法读取视频帧");
    const controller = new AbortController();
    request = controller;
    timer = setTimeout(() => controller.abort(),8000);
    const started = performance.now();
    const res = await fetch("/inspection/frame",{method:"POST",headers:{"Content-Type":"image/jpeg","X-Inspection":token},body:blob,signal:controller.signal});
    if (!res.ok) {
      if (res.status === 409 && version === generation) {token=""; captures={};}
      throw Error("服务响应 " + res.status);
    }
    const r = await res.json();
    if (generation !== version) return;
    token = r.token; frames++;
    const latency = Math.round(performance.now()-started);
    overlay.width = canvas.width; overlay.height = canvas.height;
    draw(overlay,r.boxes,r.outlines);
    clearTimeout(expiry);
    expiry = setTimeout(() => overlay.getContext("2d").clearRect(0,0,overlay.width,overlay.height),1200);
    el("pulse").textContent = "已分析 " + frames + " 帧 · 最近一帧 " + latency + " ms";
    el("status").textContent = r.status.replace(/第 1 件/g,"第 "+piece+" 件");
    if (r.locked) {
      draw(canvas,r.boxes,r.outlines);
      captures[r.view] = {image:canvas.toDataURL("image/jpeg",0.78), message:r.message, ng:r.views[r.view][0]};
      if (r.done) {
        const ng = Object.values(captures).some(v => v.ng);
        history = [...history, "第 "+piece+" 件 · "+(ng ? "NG · 模拟剔除" : "OK · 模拟放行")].slice(-10);
      }
      const report = {piece, time:new Date().toLocaleString(), captures, done:r.done, history};
      try {sessionStorage.setItem(key,JSON.stringify(report));}
      catch {el("status").textContent += "\n浏览器无法保存标注图。";}
    }
    complete = r.done;
    if (complete) el("pulse").textContent += " · 本件完成";
  } catch (error) {
    if (generation === version) {
      overlay.getContext("2d").clearRect(0,0,overlay.width,overlay.height);
      el("pulse").textContent = "检测中断，正在重试：" + error.message;
    }
  } finally {
    clearTimeout(timer);
    if (generation === version && !complete && stream) setTimeout(() => loop(version),250);
  }
}
function reportPage() {
  el("realtime").hidden = true; el("results").hidden = false;
  let report;
  try {report = JSON.parse(sessionStorage.getItem(key));} catch {}
  if (!report) {el("report").textContent = "暂无锁定画面。完成侧面连续三帧检测后，这里会显示第一张标注图。"; return;}
  const values = Object.values(report.captures);
  const verdict = !report.done ? "待检口部" : values.some(v=>v.ng) ? "NG · 模拟剔除" : "OK · 模拟放行";
  const title = document.createElement("h2");
  title.textContent = "第 "+report.piece+" 件 · "+verdict;
  el("report").append(title,document.createTextNode(report.time));
  for (const [view, item] of Object.entries(report.captures)) {
    const fig=document.createElement("figure"), img=document.createElement("img"), caption=document.createElement("figcaption");
    img.src=item.image; img.alt=view+"锁定帧标注";
    caption.textContent=view+" · "+(item.ng?"疑似缺陷":"未见明显异常")+" · "+item.message;
    fig.append(img,caption);el("report").append(fig);
  }
  if (report.history?.length) {
    const heading=document.createElement("h2"), log=document.createElement("pre");
    heading.textContent="最近完成的工件"; log.textContent=report.history.join("\n");
    el("report").append(heading,log);
  }
}
if (location.pathname.endsWith("/results")) reportPage();
else {
  el("start").onclick=()=>openCamera();
  el("swap").onclick=()=>openCamera(true);
  el("stop").onclick=clean;
  el("next").onclick=()=>{
    generation++;request?.abort();clearTimeout(expiry);
    overlay.getContext("2d").clearRect(0,0,overlay.width,overlay.height);
    token="";frames=0;captures={};complete=false;piece++;
    el("status").textContent="第 "+piece+" 件 · 待检侧面";
    loop(generation);
  };
  window.addEventListener("pagehide",clean);
  document.addEventListener("visibilitychange",()=>{if(document.hidden) clean();});
}
