#pragma once
#include <Arduino.h>
static const char PORTAL_HTML[] PROGMEM = R"HTML(<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>桌宠网络设置</title>
<style>body{font:17px system-ui;background:#f1f5f9;color:#162c43;margin:0}main{max-width:440px;margin:30px auto;padding:25px;background:white;border-radius:18px}input,button,select{box-sizing:border-box;width:100%;font:inherit;padding:12px;margin:8px 0;border:1px solid #cbd5e1;border-radius:9px}button{background:#116e88;color:white;cursor:pointer}small{color:#52677a}#status{padding:15px;background:#e9f4f7;border-radius:8px}label{display:block;margin-top:12px}</style>
<main><h1>桌宠网络设置</h1><p>选择家里的 2.4 GHz Wi-Fi，连接成功后自动保存。</p>
<button id="scan" type="button">扫描附近 Wi-Fi</button><select id="networks"><option value="">请选择，或在下方手动输入</option></select>
<form id="form"><label>Wi-Fi 名称<input id="ssid" name="ssid" required autocomplete="off"></label>
<label>Wi-Fi 密码<input id="password" name="password" type="password" autocomplete="new-password"></label>
<small>开放网络可留空；本版支持普通个人 Wi-Fi，不支持校园网网页认证。</small>
<button id="connect">测试并保存</button></form><p id="status">等待配置</p>
<small>此热点没有互联网是正常现象，请保持连接。成功后手机可以切回原来的网络。</small></main>
<script>
const $=s=>document.getElementById(s); let submitted=false;
const labels={provisioning:'等待配置',connecting_candidate:'正在连接，最多等待 20 秒…',connecting_saved:'正在连接已保存的网络…',saving:'正在保存…',connected:'已连接路由器，配置已保存。设备热点稍后关闭。',offline:'暂时断线，设备会自动重连'};
$('networks').onchange=()=>{$('ssid').value=$('networks').value};
async function scan(){try{const r=await fetch('/api/scan');const d=await r.json();if(r.status===409){$('status').textContent=d.error;return}if(d.scanning){$('status').textContent='正在扫描…';setTimeout(scan,1000);return} $('networks').replaceChildren(new Option('请选择，或手动输入',''));for(const n of d.networks){$('networks').add(new Option(n.ssid+' ('+n.rssi+' dBm)',n.ssid))}$('status').textContent='扫描完成'}catch(e){$('status').textContent='无法连接设备，请检查手机 Wi-Fi'}}
$('scan').onclick=scan;
$('form').onsubmit=async e=>{e.preventDefault();$('connect').disabled=true;try{const r=await fetch('/api/connect',{method:'POST',body:new URLSearchParams(new FormData($('form')))});const d=await r.json();if(!r.ok){$('status').textContent=d.error;$('connect').disabled=false;return}submitted=true;$('password').value='';$('status').textContent='正在连接…'}catch(e){$('status').textContent='提交失败，请保持连接设备热点';$('connect').disabled=false}};
setInterval(async()=>{if(!submitted)return;try{const d=await(await fetch('/api/status')).json();$('status').textContent=d.error||labels[d.state]||d.state;if(d.state==='connected'){submitted=false;$('connect').disabled=false}if(d.state==='provisioning'){$('connect').disabled=false;submitted=false}}catch(e){$('status').textContent='设备连接暂时中断，请重连热点查看结果；不能据此判断配网成功。'}},1000);
</script></html>)HTML";
