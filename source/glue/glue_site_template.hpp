#pragma once

//bx261219
namespace SitePage {
static const char pageTemplate[] =
u8R"ZAY(<!doctype html>
<!-- GenZay:page-v1 -->
<html lang="{{LANG}}">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="theme-color" content="#ffffff">
  <meta name="referrer" content="no-referrer">
  <title>{{APP}} · ZayApp</title>
  <meta name="description" content="{{DESCRIPTION}}">
  <link rel="icon" href="{{ICON}}">
  <link rel="apple-touch-icon" href="{{ICON}}">
  <meta property="og:type" content="website">
  <meta property="og:site_name" content="ZayApp">
  <meta property="og:title" content="{{APP}} · ZayApp">
  <meta property="og:description" content="{{DESCRIPTION}}">
  <meta name="twitter:card" content="summary">
  <meta name="twitter:title" content="{{APP}} · ZayApp">
  <meta name="twitter:description" content="{{DESCRIPTION}}">
  {{SOCIAL}}
  <style>
    :root{color-scheme:light;--ink:#182334;--muted:#526177;--line:#dae1ed;--blue:#3459c9;
      font:16px/1.6 SUIT,"Apple SD Gothic Neo","Malgun Gothic",Arial,"Noto Sans CJK KR",sans-serif;color:var(--ink)}
    *{box-sizing:border-box}
    body,h1,h2,h3,p,ul{margin:0}
    body{min-height:100vh;background:radial-gradient(ellipse at 85% 18%,#ffefe1,transparent 50%),radial-gradient(ellipse at 5% 88%,#eaf0ff,transparent 54%),#f7f9fd;-webkit-font-smoothing:antialiased}
    a{color:inherit;text-decoration:none}
    button,input,select{font:inherit;color:inherit}
    button,select{cursor:pointer}
    button,a,select{-webkit-tap-highlight-color:transparent}
    :focus-visible{outline:3px solid var(--blue);outline-offset:4px}
    [hidden],.js-only,#launch[href="#"]{display:none!important}
    #address:has(input[value=""]):not(.ready){display:none}
    h1,h2,h3,p{overflow-wrap:anywhere}
    :lang(ko){word-break:keep-all}
    :lang(ja){line-break:strict}
    svg{flex:none;display:block;fill:none;stroke:currentColor;stroke-width:1.8;stroke-linecap:round;stroke-linejoin:round}
    .wrap{width:min(1080px,100% - 80px);margin:auto}
    header{background:#fff;border-bottom:1px solid var(--line)}
    .top,.brand,.tools,.identity,.actions,#launch,.row,button,.download,.meta,.availability{display:flex;align-items:center}
    .top{min-height:84px;justify-content:space-between}
    .brand{font-size:1.5rem;font-weight:800;line-height:1.2;letter-spacing:-.04em}
    .brand img{margin-right:10px}
    #share{margin-right:12px}
    #language,#share{background:#fff;border:1px solid var(--line);border-radius:10px;font-size:.875rem;padding:8px 10px;min-height:42px}
    #share:hover,#language:hover{background:#f7f9fd;border-color:#c6d0e3}
    main.wrap{display:grid;grid-template-columns:1fr 1fr;gap:clamp(40px,6vw,80px);align-items:center;padding:clamp(60px,14vh,155px) 0}
    main section,.identity>div{min-width:0}
    .identity .icon{margin-right:19px}
    .icon{flex:none;display:grid;place-items:center;width:86px;height:86px;border-radius:21px;background:white;box-shadow:0 6px 20px #23325215;overflow:hidden}
    .icon img{width:100%;height:100%;object-fit:contain;grid-area:1/1;display:block;background:#fff}
    #monogram{grid-area:1/1;font-size:2.5rem;font-weight:750;color:var(--blue)}
    h1{font-weight:800;font-size:clamp(2.3rem,3.6vw,3.2rem);line-height:1.2;letter-spacing:-.05em;text-wrap:balance}
    .meta{margin-top:8px;flex-wrap:wrap;color:#566681;font-size:.84rem;font-weight:600;overflow-wrap:anywhere}
    .availability{margin-right:10px;color:#07715c;font-weight:650}
    .availability::before{content:"";margin-right:7px;width:8px;height:8px;border-radius:50%;background:#0fa88a}
    .version{border-left:1px solid #c8d1e1;padding-left:11px;line-height:1.1}
    #live[hidden]+.version{border:0;padding:0}
    .rev{margin-left:10px;color:#647187}
    #summary{font-size:1.18rem;color:#3e4d65;line-height:1.8;margin-top:26px;letter-spacing:-.018em;white-space:pre-line}
    .actions{flex-wrap:wrap;margin:16px 0 0 -23px}
    .actions>a{margin:12px 0 0 23px}
    #launch svg{margin-left:9px}
    #share-text,#copy-text{margin-left:8px}
    #launch,button{justify-content:center;font-weight:650;line-height:1.4;border-radius:12px}
    #launch{background:var(--blue);color:white;min-height:54px;padding:13px 26px;box-shadow:0 5px 14px #365bce29;font-size:1.07rem}
    #launch:hover{background:#2447ae}
    .download svg{margin-right:7px}
    .download{color:#34435b;font-size:.925rem;font-weight:600;min-height:44px}
    .download:hover{color:var(--blue);text-decoration:underline;text-underline-offset:4px}
    #address{margin-top:30px;padding-top:22px;border-top:1px solid var(--line);position:relative}
    label{display:block;font-size:.93rem;font-weight:650}
    .row{margin-top:9px;border:1px solid #cdd6e6;background:#fff;border-radius:12px;padding:6px 6px 6px 15px}
    #site-address{flex:1;min-width:0;text-overflow:ellipsis;border:0;background:transparent;font:.9rem/1.7 Consolas,monospace;color:#243a5b;padding:4px 0}
    #copy-button{margin-left:8px;background:#eaf0ff;border:0;color:#284fbb;font-size:.89rem;padding:10px 13px;min-height:42px;border-radius:8px}
    #copy-button:hover{background:#dce6ff}
    #copy-status,#offline{color:var(--blue);font-size:.9rem;margin-top:8px}
    #copy-status{position:absolute;left:0;top:100%}
    .guide{border:1px solid #e4e5e9;border-radius:24px;background:#fff;box-shadow:0 22px 65px #29395712;padding:clamp(24px,3.1vw,40px)}
    h2{font-size:1.5rem;line-height:1.4;letter-spacing:-.035em}
    ul{list-style:none;display:grid;gap:25px;padding:26px 0 0}
    li{display:grid;grid-template-columns:auto minmax(0,1fr);gap:15px}
    .symbol{display:grid;place-items:center;color:#b34412;background:#fff0e4;width:39px;height:39px;border-radius:12px}
    h3{font-size:1.055rem;line-height:1.5;letter-spacing:-.016em;margin-bottom:5px}
    #pc-address{display:block;margin-top:8px;color:#934016;font:.86rem/1.5 Consolas,monospace;overflow-wrap:anywhere;user-select:all}
    .guide p{color:var(--muted);font-size:.96rem;line-height:1.75;white-space:pre-line}
    @media(max-width:900px){
      .wrap{width:min(600px,100% - 48px)}
      main.wrap{grid-template-columns:minmax(0,1fr);gap:44px;padding:44px 0}
      .top{min-height:74px}
      .guide{padding:30px}
    }
    @media(max-width:540px){
      .wrap{width:calc(100% - 36px)}
      .brand{font-size:1.23rem}
      .brand img{width:34px;height:34px;margin-right:7px}
      #share{margin-right:8px}
      #language,#share{padding:7px;font-size:.8rem}
      main.wrap{padding:34px 0;gap:38px}
      .identity .icon{margin-right:13px}
      .icon{width:65px;height:65px;border-radius:16px}
      h1{font-size:clamp(1.65rem,7vw,2.18rem)}
      .meta{font-size:.765rem}
      #summary{margin-top:20px;font-size:1.03rem}
      .actions{margin:15px 0 0 -16px}
      .actions>a{margin:6px 0 0 16px}
      #launch{min-height:48px;padding:11px 18px;font-size:.97rem}
      .download{font-size:.85rem}
      #address{margin-top:20px;padding-top:18px}
      .row{padding-left:10px}
      #site-address{font-size:.77rem}
      #copy-button{padding:11px;margin-left:4px}
      .guide{border-radius:18px;padding:23px 19px}
      h2{font-size:1.3rem}
      ul{padding-top:21px;gap:19px}
      li{gap:11px}
      .symbol{width:33px;height:33px;border-radius:10px}
      h3{font-size:1rem}
      .guide p{font-size:.92rem}
    }
    @media(max-width:356px){
      .actions{flex-direction:column;align-items:stretch;margin:20px 0 0}
      .actions>a{margin:0;justify-content:center}
      #pc-address{font-size:.73rem;letter-spacing:-.02em}
    }
    @media(min-width:901px) and (max-width:1090px){#site-address{font-size:.8rem}}
    @media(max-width:540px),(min-width:901px) and (max-width:1090px){
      #copy-text,#share-text{position:absolute;width:1px;height:1px;overflow:hidden;clip-path:inset(50%)}
    }
  </style>
</head>
<body>
  <header>
    <div class="wrap top">
)ZAY"
u8R"ZAY(      <a class="brand" href="https://zayapphome.com/"><img src="data:image/svg+xml;base64,PD94bWwgdmVyc2lvbj0iMS4wIiBlbmNvZGluZz0iVVRGLTgiPz4KPHN2ZyB4bWxucz0iaHR0cDovL3d3dy53My5vcmcvMjAwMC9zdmciIHdpZHRoPSI1MTIiIGhlaWdodD0iNTEyIiB2aWV3Qm94PSIwIDAgNTEyIDUxMiIgcm9sZT0iaW1nIiBhcmlhLWxhYmVsbGVkYnk9InRpdGxlIGRlc2MiPgogIDx0aXRsZSBpZD0idGl0bGUiPlpheUFwcCBpY29uPC90aXRsZT4KICA8ZGVzYyBpZD0iZGVzYyI+Rm91ciBsdW1pbm91cyBjb25uZWN0ZWQgY29sb3Igbm9kZXMgc3Vycm91bmRpbmcgYSBzaWx2ZXIgcGxheSBzeW1ib2wgb24gYSBnbG9zc3kgZGFyayByb3VuZGVkIHNxdWFyZS48L2Rlc2M+CiAgPGRlZnM+CiAgICA8IS0tIFRoZSBncmFwaGljIGlzIGNvbXBvc2VkIGVudGlyZWx5IG9mIHZlY3RvciBwYXRocywgZ3JhZGllbnRzLCBhbmQgU1ZHIGZpbHRlcnMuIC0tPgogICAgPHJhZGlhbEdyYWRpZW50IGlkPSJ0aWxlIiBjeD0iNDglIiBjeT0iMzYlIiByPSI3NyUiPgogICAgICA8c3RvcCBvZmZzZXQ9IjAiIHN0b3AtY29sb3I9IiMxNTFCMjUiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuNTQiIHN0b3AtY29sb3I9IiMwNzBCMTEiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjMDEwMzA2Ii8+CiAgICA8L3JhZGlhbEdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJ0aWxlUmltIiB4MT0iMCIgeTE9IjAiIHgyPSIwLjkzIiB5Mj0iMSI+CiAgICAgIDxzdG9wIG9mZnNldD0iMCIgc3RvcC1jb2xvcj0iI0I2QzREMyIgc3RvcC1vcGFjaXR5PSIuOTIiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuMTciIHN0b3AtY29sb3I9IiM0RDY1NzgiIHN0b3Atb3BhY2l0eT0iLjY1Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjQ4IiBzdG9wLWNvbG9yPSIjMTAxOTIzIiBzdG9wLW9wYWNpdHk9Ii4yIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjc2IiBzdG9wLWNvbG9yPSIjMjUzMDQwIiBzdG9wLW9wYWNpdHk9Ii4yMiIvPgogICAgICA8c3RvcCBvZmZzZXQ9IjEiIHN0b3AtY29sb3I9IiNBMkFGQkMiIHN0b3Atb3BhY2l0eT0iLjU2Ii8+CiAgICA8L2xpbmVhckdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJ0b3BSaW0iIHgxPSIwIiB5MT0iMCIgeDI9IjAiIHkyPSIxIj4KICAgICAgPHN0b3Agb2Zmc2V0PSIwIiBzdG9wLWNvbG9yPSIjRURGNUZGIiBzdG9wLW9wYWNpdHk9Ii45MCIvPgogICAgICA8c3RvcCBvZmZzZXQ9Ii4yNCIgc3RvcC1jb2xvcj0iI0E3QkJDQiIgc3RvcC1vcGFjaXR5PSIuNDgiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjMDMwNzEwIiBzdG9wLW9wYWNpdHk9IjAiLz4KICAgIDwvbGluZWFyR3JhZGllbnQ+CiAgICA8bGluZWFyR3JhZGllbnQgaWQ9ImNocm9tZUgiIHgxPSIwIiB5MT0iMCIgeDI9IjAiIHkyPSIxIj4KICAgICAgPHN0b3Agb2Zmc2V0PSIwIiBzdG9wLWNvbG9yPSIjMjMzNjQ3Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjA4IiBzdG9wLWNvbG9yPSIjOERBOUI4Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjE2IiBzdG9wLWNvbG9yPSIjRjdGRkZGIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjMzIiBzdG9wLWNvbG9yPSIjOTZCNEM1Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjQ5IiBzdG9wLWNvbG9yPSIjRENFQUY1Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjU4IiBzdG9wLWNvbG9yPSIjRkZGRkZGIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjgzIiBzdG9wLWNvbG9yPSIjQTVCOENFIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjk0IiBzdG9wLWNvbG9yPSIjMkM0MzU5Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iMSIgc3RvcC1jb2xvcj0iIzA3MTgyNCIvPgogICAgPC9saW5lYXJHcmFkaWVudD4KICAgIDxsaW5lYXJHcmFkaWVudCBpZD0iY2hyb21lViIgeDE9IjAiIHkxPSIwIiB4Mj0iMSIgeTI9IjAiPgogICAgICA8c3RvcCBvZmZzZXQ9IjAiIHN0b3AtY29sb3I9IiMwNzFDMkEiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuMDgiIHN0b3AtY29sb3I9IiM1MDc1OEQiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuMjEiIHN0b3AtY29sb3I9IiNERkY2RkYiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuMzYiIHN0b3AtY29sb3I9IiM4Q0FDQzAiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuNTUiIHN0b3AtY29sb3I9IiNGRkZGRkYiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuODAiIHN0b3AtY29sb3I9IiNCNUM5RDkiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuOTQiIHN0b3AtY29sb3I9IiM0QjZGOEMiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjMEUyNDM1Ii8+CiAgICA8L2xpbmVhckdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJjeWFuU3BoZXJlIiB4MT0iLjE3IiB5MT0iLjA1IiB4Mj0iLjg0IiB5Mj0iLjk5Ij4KICAgICAgPHN0b3Agb2Zmc2V0PSIwIiBzdG9wLWNvbG9yPSIjRDhGRkZGIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjE0IiBzdG9wLWNvbG9yPSIjNDVGRkZGIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjUwIiBzdG9wLWNvbG9yPSIjMDRERURCIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjg1IiBzdG9wLWNvbG9yPSIjMDBCNUM1Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iMSIgc3RvcC1jb2xvcj0iIzAxN0M5QyIvPgogICAgPC9saW5lYXJHcmFkaWVudD4KICAgIDxsaW5lYXJHcmFkaWVudCBpZD0iZ29sZFNwaGVyZSIgeDE9Ii4xNiIgeTE9Ii4wNiIgeDI9Ii44NSIgeTI9IjEiPgogICAgICA8c3RvcCBvZmZzZXQ9IjAiIHN0b3AtY29sb3I9IiNGRkZGQzkiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuMTciIHN0b3AtY29sb3I9IiNGRkZGMjkiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuNTIiIHN0b3AtY29sb3I9IiNGRkM0MDAiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuODUiIHN0b3AtY29sb3I9IiNGRjkyMDAiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjQUU0QzAwIi8+CiAgICA8L2xpbmVhckdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJwaW5rU3BoZXJlIiB4MT0iLjE2IiB5MT0iLjA1IiB4Mj0iLjg1IiB5Mj0iMSI+CiAgICAgIDxzdG9wIG9mZnNldD0iMCIgc3RvcC1jb2xvcj0iI0ZGQ0FGMSIvPgogICAgICA8c3RvcCBvZmZzZXQ9Ii4yIiBzdG9wLWNvbG9yPSIjRkY2MEQwIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjU1IiBzdG9wLWNvbG9yPSIjRkYwOTk0Ii8+CiAgICAgIDxzdG9wIG9mZnNldD0iLjg4IiBzdG9wLWNvbG9yPSIjRDAwMDYzIi8+CiAgICAgIDxzdG9wIG9mZnNldD0iMSIgc3RvcC1jb2xvcj0iIzhFMEE1OSIvPgogICAgPC9saW5lYXJHcmFkaWVudD4KICAgIDxsaW5lYXJHcmFkaWVudCBpZD0iYmx1ZVNwaGVyZSIgeDE9Ii4xNSIgeTE9Ii4wNSIgeDI9Ii44NiIgeTI9IjEiPgogICAgICA8c3RvcCBvZmZzZXQ9IjAiIHN0b3AtY29sb3I9IiNDNEZGRkYiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuMTgiIHN0b3AtY29sb3I9IiM0MEU5RkYiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuNTIiIHN0b3AtY29sb3I9IiMwMDhGRkMiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIuODMiIHN0b3AtY29sb3I9IiMwMDU4RTYiLz4KICAgICAgPHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjMDAxQzk5Ii8+CiAgICA8L2xpbmVhckdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJjeWFuUmluZyIgeDE9IjAiIHkxPSIwIiB4Mj0iMSIgeTI9IjEiPjxzdG9wIHN0b3AtY29sb3I9IiNBNkZGRkYiLz48c3RvcCBvZmZzZXQ9Ii40IiBzdG9wLWNvbG9yPSIjMDlGOUVFIi8+PHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjMDI4NjlGIi8+PC9saW5lYXJHcmFkaWVudD4KICAgIDxsaW5lYXJHcmFkaWVudCBpZD0iZ29sZFJpbmciIHgxPSIwIiB5MT0iMCIgeDI9IjEiIHkyPSIxIj48c3RvcCBzdG9wLWNvbG9yPSIjRkZGRjk2Ii8+PHN0b3Agb2Zmc2V0PSIuNCIgc3RvcC1jb2xvcj0iI0ZGRDgwMCIvPjxzdG9wIG9mZnNldD0iMSIgc3RvcC1jb2xvcj0iI0Q2NUEwMCIvPjwvbGluZWFyR3JhZGllbnQ+CiAgICA8bGluZWFyR3JhZGllbnQgaWQ9InBpbmtSaW5nIiB4MT0iMCIgeTE9IjAiIHgyPSIxIiB5Mj0iMSI+PHN0b3Agc3RvcC1jb2xvcj0iI0ZGQzJFOSIvPjxzdG9wIG9mZnNldD0iLjQiIHN0b3AtY29sb3I9IiNGRjBBOTEiLz48c3RvcCBvZmZzZXQ9IjEiIHN0b3AtY29sb3I9IiNDMDAwNTMiLz48L2xpbmVhckdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJibHVlUmluZyIgeDE9IjAiIHkxPSIwIiB4Mj0iMSIgeTI9IjEiPjxzdG9wIHN0b3AtY29sb3I9IiM5NUZBRkYiLz48c3RvcCBvZmZzZXQ9Ii40IiBzdG9wLWNvbG9yPSIjMEQ5REZGIi8+PHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjMDAzMUE3Ii8+PC9saW5lYXJHcmFkaWVudD4KICAgIDxsaW5lYXJHcmFkaWVudCBpZD0idHJpYW5nbGVSaW0iIHgxPSIwIiB5MT0iMCIgeDI9Ii45NSIgeTI9IjEiPgogICAgICA8c3RvcCBzdG9wLWNvbG9yPSIjRkVGRkZGIi8+PHN0b3Agb2Zmc2V0PSIuMyIgc3RvcC1jb2xvcj0iIzg4QkZENSIvPjxzdG9wIG9mZnNldD0iLjY1IiBzdG9wLWNvbG9yPSIjM0I2NDdEIi8+PHN0b3Agb2Zmc2V0PSIxIiBzdG9wLWNvbG9yPSIjQjBEQkU4Ii8+CiAgICA8L2xpbmVhckdyYWRpZW50PgogICAgPGxpbmVhckdyYWRpZW50IGlkPSJ0cmlhbmdsZUJvZHkiIHgxPSIuMTIiIHkxPSIuMDQiIHgyPSIuOTEiIHkyPSIxIj4KICAgICAgPHN0b3Agc3RvcC1jb2xvcj0iI0ZGRkZGRiIvPjxzdG9wIG9mZnNldD0iLjM4IiBzdG9wLWNvbG9yPSIjRjNGOEZGIi8+PHN0b3Agb2Zmc2V0PSIuNzIiIHN0b3AtY29sb3I9IiNFNkVFRjciLz48c3RvcCBvZmZzZXQ9IjEiIHN0b3AtY29sb3I9IiNBRUJFRDEiLz4KICAgIDwvbGluZWFyR3JhZGllbnQ+CiAgICA8ZmlsdGVyIGlkPSJ0aWxlU2hhZG93IiB4PSItMzAlIiB5PSItMzAlIiB3aWR0aD0iMTYwJSIgaGVpZ2h0PSIxNzAlIj48ZmVHYXVzc2lhbkJsdXIgc3RkRGV2aWF0aW9uPSIxMCIvPjwvZmlsdGVyPgogICAgPGZpbHRlciBpZD0iZ2xvd1NvZnQiIHg9Ii05MCUiIHk9Ii05MCUiIHdpZHRoPSIyODAlIiBoZWlnaHQ9IjI4MCUiPjxmZUdhdXNzaWFuQmx1ciBzdGREZXZpYXRpb249IjEzIi8+PC9maWx0ZXI+CiAgICA8ZmlsdGVyIGlkPSJnbG93VGlnaHQiIHg9Ii00MCUiIHk9Ii00MCUiIHdpZHRoPSIxODAlIiBoZWlnaHQ9IjE4MCUiPjxmZUdhdXNzaWFuQmx1ciBzdGREZXZpYXRpb249IjUiLz48L2ZpbHRlcj4KICAgIDxmaWx0ZXIgaWQ9ImJhclNoYWRvdyIgeD0iLTI1JSIgeT0iLTI1JSIgd2lkdGg9IjE1MCUiIGhlaWdodD0iMTUwJSI+PGZlR2F1c3NpYW5CbHVyIHN0ZERldmlhdGlvbj0iNSIvPjwvZmlsdGVyPgogICAgPGZpbHRlciBpZD0icGxheVNoYWRvdyIgeD0iLTM1JSIgeT0iLTM1JSIgd2lkdGg9IjE3MCUiIGhlaWdodD0iMTgwJSI+PGZlR2F1c3NpYW5CbHVyIHN0ZERldmlhdGlvbj0iNyIvPjwvZmlsdGVyPgogICAgPGNsaXBQYXRoIGlkPSJ0aWxlQ2xpcCI+PHJlY3QgeD0iMTQiIHk9IjE0IiB3aWR0aD0iNDg0IiBoZWlnaHQ9IjQ4NCIgcng9Ijk4Ii8+PC9jbGlwUGF0aD4KICA8L2RlZnM+CgogIDwhLS0gYmxhY2ssIHNvZnRseSBpbGx1bWluYXRlZCBhcHAgdGlsZSAtLT4KICA8cmVjdCB4PSIxNCIgeT0iMTQiIHdpZHRoPSI0ODQiIGhlaWdodD0iNDg0IiByeD0iOTgiIGZpbGw9InVybCgjdGlsZSkiIHN0cm9rZT0idXJsKCN0aWxlUmltKSIgc3Ryb2tlLXdpZHRoPSIzIi8+CiAgPGcgY2xpcC1wYXRoPSJ1cmwoI3RpbGVDbGlwKSI+CiAgICA8cGF0aCBkPSJNMjUgMTA0IEMzMiA1MSA2OCAyMyAxMjMgMTkgQzIwNyAxMiAzMTcgMTIgMzk4IDE4IEM0NDggMjIgNDgwIDUzIDQ5MCA5NyIgZmlsbD0ibm9uZSIgc3Ryb2tlPSJ1cmwoI3RvcFJpbSkiIHN0cm9rZS13aWR0aD0iNSIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIiBvcGFjaXR5PSIuNzYiLz4KICAgIDxwYXRoIGQ9Ik0yNyAxMDUgQzM4IDU0IDY4IDMwIDEyOSAyNSIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjRjFGQ0ZGIiBzdHJva2Utd2lkdGg9IjIiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIgb3BhY2l0eT0iLjM4Ii8+CiAgICA8ZWxsaXBzZSBjeD0iMjQwIiBjeT0iMCIgcng9IjE4MCIgcnk9Ijc1IiBmaWxsPSIjOEJBNUI5IiBvcGFjaXR5PSIuMDciIGZpbHRlcj0idXJsKCNnbG93U29mdCkiLz4KICA8L2c+CgogIDwhLS0gcmVjdGFuZ3VsYXIgY29ubmVjdGluZyBmcmFtZSwgc2N1bHB0ZWQgYXMgbWlycm9yZWQgY2hyb21lIC0tPgogIDxnIG9wYWNpdHk9Ii43IiBmaWx0ZXI9InVybCgjYmFyU2hhZG93KSI+CiAgICA8cmVjdCB4PSIxMjQiIHk9IjExMSIgd2lkdGg9IjI2MiIgaGVpZ2h0PSI0OSIgcng9IjE2IiBmaWxsPSIjQThFM0YwIi8+CiAgICA8cmVjdCB4PSIxMjQiIHk9IjMzMSIgd2lkdGg9IjI2MiIgaGVpZ2h0PSI0OSIgcng9IjE2IiBmaWxsPSIjQThENkZGIi8+CiAgICA8cmVjdCB4PSIxMTMiIHk9IjEyMSIgd2lkdGg9IjQ5IiBoZWlnaHQ9IjI1NyIgcng9IjE2IiBmaWxsPSIjODNDNkU2Ii8+CiAgICA8cmVjdCB4PSIzNTAiIHk9IjEyMSIgd2lkdGg9IjQ5IiBoZWlnaHQ9IjI1NyIgcng9IjE2IiBmaWxsPSIjODhDQUZGIi8+CiAgPC9nPgogIDxyZWN0IHg9IjEyMyIgeT0iMTEyIiB3aWR0aD0iMjY2IiBoZWlnaHQ9IjQ2IiByeD0iMTIiIGZpbGw9InVybCgjY2hyb21lSCkiLz4KICA8cmVjdCB4PSIxMjMiIHk9IjMzMiIgd2lkdGg9IjI2NiIgaGVpZ2h0PSI0NiIgcng9IjEyIiBmaWxsPSJ1cmwoI2Nocm9tZUgpIi8+CiAgPHJlY3QgeD0iMTE0IiB5PSIxMjYiIHdpZHRoPSI0NSIgaGVpZ2h0PSIyNDkiIHJ4PSIxMiIgZmlsbD0idXJsKCNjaHJvbWVWKSIvPgogIDxyZWN0IHg9IjM1MyIgeT0iMTI2IiB3aWR0aD0iNDUiIGhlaWdodD0iMjQ5IiByeD0iMTIiIGZpbGw9InVybCgjY2hyb21lVikiLz4KICA8IS0tIHN1YnRsZSB3aGl0ZSBzcGVjdWxhciB0cmltcywgbWFza2VkIG5hdHVyYWxseSBieSBjb2xvciBodWJzIC0tPgogIDxwYXRoIGQ9Ik0xNjggMTE5IEgzNDIiIHN0cm9rZT0iI0ZGRkZGRiIgc3Ryb2tlLW9wYWNpdHk9Ii43NiIgc3Ryb2tlLX)ZAY"
u8R"ZAY(dpZHRoPSIyLjciIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0xNjggMzM4IEgzNDIiIHN0cm9rZT0iI0ZGRkZGRiIgc3Ryb2tlLW9wYWNpdHk9Ii41NSIgc3Ryb2tlLXdpZHRoPSIyLjYiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0xMjEgMTY1IFYzMjgiIHN0cm9rZT0iI0Y3RkZGRiIgc3Ryb2tlLW9wYWNpdHk9Ii40NCIgc3Ryb2tlLXdpZHRoPSIyLjMiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDxwYXRoIGQ9Ik0zNjAgMTY1IFYzMjgiIHN0cm9rZT0iI0Y3RkZGRiIgc3Ryb2tlLW9wYWNpdHk9Ii4zOSIgc3Ryb2tlLXdpZHRoPSIyLjMiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgoKICA8IS0tIGNlbnRyYWwgcmFpc2VkIGJldmVsZWQgcGxheSBidXR0b24gLS0+CiAgPHBhdGggZD0iTTIyNSAxODggQzIxMyAxODEgMTk4IDE4OCAxOTggMjA3IEwyMDMgMjg4IEMyMDQgMzA3IDIxNiAzMTUgMjMyIDMwNiBMMzA3IDI2MSBDMzIyIDI1MiAzMjIgMjQwIDMwNyAyMzEgWiIgZmlsbD0iIzAwMDAwMCIgb3BhY2l0eT0iLjY4IiBmaWx0ZXI9InVybCgjcGxheVNoYWRvdykiIHRyYW5zZm9ybT0idHJhbnNsYXRlKDAgNikiLz4KICA8cGF0aCBkPSJNMjI2IDE4NiBDMjExIDE3NyAxOTYgMTg2IDE5NSAyMDUgTDIwMCAyODkgQzIwMCAzMDggMjEyIDMxNSAyMzEgMzA2IEwzMDggMjYyIEMzMjQgMjUyIDMyNCAyMzkgMzA3IDIyOSBaIiBmaWxsPSJ1cmwoI3RyaWFuZ2xlUmltKSIgc3Ryb2tlPSIjQjVFMUVFIiBzdHJva2Utd2lkdGg9IjIuMiIvPgogIDxwYXRoIGQ9Ik0yMjcgMTk3IEMyMTkgMTkyIDIwNyAxOTYgMjA3IDIwOSBMMjExIDI4NSBDMjExIDI5NSAyMTkgMzAxIDIyOSAyOTUgTDMwMSAyNTUgQzMxMCAyNTAgMzEwIDI0NSAzMDAgMjM5IFoiIGZpbGw9InVybCgjdHJpYW5nbGVCb2R5KSIgc3Ryb2tlPSIjRkZGRkZGIiBzdHJva2Utb3BhY2l0eT0iLjciIHN0cm9rZS13aWR0aD0iMS41Ii8+CiAgPHBhdGggZD0iTTIxNSAyMDggQzIxNSAyMDIgMjE5IDE5OSAyMjYgMjAyIiBmaWxsPSJub25lIiBzdHJva2U9IiNGRkZGRkYiIHN0cm9rZS13aWR0aD0iMyIgc3Ryb2tlLWxpbmVjYXA9InJvdW5kIiBvcGFjaXR5PSIuODMiLz4KCiAgPCEtLSBGb3VyIGx1bWlub3VzIHJvdW5kIGNvbm5lY3RvcnM6IG91dGVyIGdsb3csIGNvbG9yZWQgcmltLCBnbG9zc3kgbGVucyAtLT4KICA8Zz4KICAgIDwhLS0gdHVycXVvaXNlIC0tPgogICAgPGNpcmNsZSBjeD0iMTM5IiBjeT0iMTMyIiByPSI1MyIgZmlsbD0iIzAwRkZFQiIgb3BhY2l0eT0iLjcyIiBmaWx0ZXI9InVybCgjZ2xvd1NvZnQpIi8+CiAgICA8Y2lyY2xlIGN4PSIxMzkiIGN5PSIxMzIiIHI9IjUwIiBmaWxsPSJub25lIiBzdHJva2U9IiMxMUZCRTkiIHN0cm9rZS13aWR0aD0iOCIgb3BhY2l0eT0iLjc4IiBmaWx0ZXI9InVybCgjZ2xvd1RpZ2h0KSIvPgogICAgPGNpcmNsZSBjeD0iMTM5IiBjeT0iMTMyIiByPSI0OCIgZmlsbD0iIzA0NDc1NiIgc3Ryb2tlPSJ1cmwoI2N5YW5SaW5nKSIgc3Ryb2tlLXdpZHRoPSI4Ii8+CiAgICA8Y2lyY2xlIGN4PSIxMzkiIGN5PSIxMzIiIHI9IjQwIiBmaWxsPSJ1cmwoI2N5YW5TcGhlcmUpIiBzdHJva2U9IiM2NkZGRkYiIHN0cm9rZS1vcGFjaXR5PSIuNTIiIHN0cm9rZS13aWR0aD0iMS40Ii8+CiAgICA8cGF0aCBkPSJNMTExIDExNSBDMTE4IDEwMCAxMzEgOTUgMTQ1IDk3IiBmaWxsPSJub25lIiBzdHJva2U9IiNGNEZGRkYiIHN0cm9rZS1vcGFjaXR5PSIuODQiIHN0cm9rZS13aWR0aD0iNS4xIiBzdHJva2UtbGluZWNhcD0icm91bmQiLz4KICAgIDwhLS0gZ29sZCAtLT4KICAgIDxjaXJjbGUgY3g9IjM3MyIgY3k9IjEzMiIgcj0iNTMiIGZpbGw9IiNGRkE5MDAiIG9wYWNpdHk9Ii43MiIgZmlsdGVyPSJ1cmwoI2dsb3dTb2Z0KSIvPgogICAgPGNpcmNsZSBjeD0iMzczIiBjeT0iMTMyIiByPSI1MCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjRkZFMDE4IiBzdHJva2Utd2lkdGg9IjgiIG9wYWNpdHk9Ii43IiBmaWx0ZXI9InVybCgjZ2xvd1RpZ2h0KSIvPgogICAgPGNpcmNsZSBjeD0iMzczIiBjeT0iMTMyIiByPSI0OCIgZmlsbD0iIzcxM0EwMCIgc3Ryb2tlPSJ1cmwoI2dvbGRSaW5nKSIgc3Ryb2tlLXdpZHRoPSI4Ii8+CiAgICA8Y2lyY2xlIGN4PSIzNzMiIGN5PSIxMzIiIHI9IjQwIiBmaWxsPSJ1cmwoI2dvbGRTcGhlcmUpIiBzdHJva2U9IiNGRkZGQTYiIHN0cm9rZS1vcGFjaXR5PSIuNjUiIHN0cm9rZS13aWR0aD0iMS40Ii8+CiAgICA8cGF0aCBkPSJNMzQ2IDExNSBDMzUyIDEwMSAzNjcgOTUgMzgwIDk4IiBmaWxsPSJub25lIiBzdHJva2U9IiNGRkZGRkYiIHN0cm9rZS1vcGFjaXR5PSIuNzUiIHN0cm9rZS13aWR0aD0iNS4xIiBzdHJva2UtbGluZWNhcD0icm91bmQiLz4KICAgIDwhLS0gcGluayAtLT4KICAgIDxjaXJjbGUgY3g9IjEzOSIgY3k9IjM1NiIgcj0iNTMiIGZpbGw9IiNGRjAwN0EiIG9wYWNpdHk9Ii43NCIgZmlsdGVyPSJ1cmwoI2dsb3dTb2Z0KSIvPgogICAgPGNpcmNsZSBjeD0iMTM5IiBjeT0iMzU2IiByPSI1MCIgZmlsbD0ibm9uZSIgc3Ryb2tlPSIjRkYxRTlEIiBzdHJva2Utd2lkdGg9IjgiIG9wYWNpdHk9Ii43MyIgZmlsdGVyPSJ1cmwoI2dsb3dUaWdodCkiLz4KICAgIDxjaXJjbGUgY3g9IjEzOSIgY3k9IjM1NiIgcj0iNDgiIGZpbGw9IiM2NTEzM0QiIHN0cm9rZT0idXJsKCNwaW5rUmluZykiIHN0cm9rZS13aWR0aD0iOCIvPgogICAgPGNpcmNsZSBjeD0iMTM5IiBjeT0iMzU2IiByPSI0MCIgZmlsbD0idXJsKCNwaW5rU3BoZXJlKSIgc3Ryb2tlPSIjRkZDMEVDIiBzdHJva2Utb3BhY2l0eT0iLjU4IiBzdHJva2Utd2lkdGg9IjEuNCIvPgogICAgPHBhdGggZD0iTTExMiAzMzkgQzExNyAzMjYgMTMxIDMyMCAxNDQgMzIzIiBmaWxsPSJub25lIiBzdHJva2U9IiNGRkYyRkMiIHN0cm9rZS1vcGFjaXR5PSIuOCIgc3Ryb2tlLXdpZHRoPSI1LjEiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogICAgPCEtLSBibHVlIC0tPgogICAgPGNpcmNsZSBjeD0iMzczIiBjeT0iMzU2IiByPSI1MyIgZmlsbD0iIzAwN0FGRiIgb3BhY2l0eT0iLjczIiBmaWx0ZXI9InVybCgjZ2xvd1NvZnQpIi8+CiAgICA8Y2lyY2xlIGN4PSIzNzMiIGN5PSIzNTYiIHI9IjUwIiBmaWxsPSJub25lIiBzdHJva2U9IiMxMjhCRkYiIHN0cm9rZS13aWR0aD0iOCIgb3BhY2l0eT0iLjc0IiBmaWx0ZXI9InVybCgjZ2xvd1RpZ2h0KSIvPgogICAgPGNpcmNsZSBjeD0iMzczIiBjeT0iMzU2IiByPSI0OCIgZmlsbD0iIzAzM0Y4OCIgc3Ryb2tlPSJ1cmwoI2JsdWVSaW5nKSIgc3Ryb2tlLXdpZHRoPSI4Ii8+CiAgICA8Y2lyY2xlIGN4PSIzNzMiIGN5PSIzNTYiIHI9IjQwIiBmaWxsPSJ1cmwoI2JsdWVTcGhlcmUpIiBzdHJva2U9IiM5M0VERkYiIHN0cm9rZS1vcGFjaXR5PSIuNTciIHN0cm9rZS13aWR0aD0iMS40Ii8+CiAgICA8cGF0aCBkPSJNMzQ2IDMzOSBDMzUyIDMyNSAzNjUgMzIyIDM3OSAzMjMiIGZpbGw9Im5vbmUiIHN0cm9rZT0iI0VGRkZGRiIgc3Ryb2tlLW9wYWNpdHk9Ii43NyIgc3Ryb2tlLXdpZHRoPSI1LjEiIHN0cm9rZS1saW5lY2FwPSJyb3VuZCIvPgogIDwvZz4KPC9zdmc+Cg==" width="42" height="42" alt="">ZayApp</a>
      <div class="tools">
        <button type="button" id="share" hidden>
          <svg width="19" height="19" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 15V3m-5 5 5-5 5 5M5 11H3v10h18V11h-2"/></svg>
          <span id="share-text" data-i18n="share">공유</span>
        </button>
        <select class="js-only" id="language" aria-label="언어 선택">
          <option value="ko" lang="ko">한국어</option><option value="en" lang="en">English</option><option value="ja" lang="ja">日本語</option>
        </select>
      </div>
    </div>
  </header>
  <main class="wrap" data-app="{{ID}}">
    <section aria-labelledby="app-name">
      <div class="identity">
        <div class="icon" aria-hidden="true"><span id="monogram">Z</span><img id="app-icon" src="{{ICON}}" alt="" width="86" height="86"></div>
        <div>
          <h1 id="app-name" dir="auto" lang="{{LANG}}">{{APP}}</h1>
          <div class="meta">
            <span id="live" class="availability" data-i18n="live" hidden>웹에서 실행 가능</span>
            <span class="version">{{VERSION}}</span><span class="rev">{{REV}}</span>
          </div>
        </div>
      </div>
      <p id="summary" dir="auto" lang="{{LANG}}">{{DESCRIPTION}}</p>
      <div class="actions">
        <a id="launch" href="{{LAUNCH}}" target="_blank" rel="noopener noreferrer">
          <span data-i18n="launch">실행하기</span>
          <svg width="18" height="18" viewBox="0 0 20 20" aria-hidden="true"><path d="M4 16 16 4M5 4h11v11"/></svg>
        </a>
        <a class="download" href="https://github.com/BonexGoo/zayapp/releases/latest" target="_blank" rel="noopener noreferrer">
          <svg width="18" height="18" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 3v12m-5-5 5 5 5-5M3 16v5h18v-5"/></svg>
          <span data-i18n="download">PC용 ZayApp 다운로드</span>
        </a>
      </div>
      <p id="offline" data-i18n="offline" hidden>웹에 배포한 뒤 앱 주소를 열면 브라우저에서 실행하고 공유할 수 있습니다.</p>
      <div id="address">
        <label for="site-address" data-i18n="address">앱 공유 링크</label>
        <div class="row">
          <input id="site-address" type="text" readonly spellcheck="false" autocomplete="off" dir="ltr" value="{{SHARE}}">
          <button class="js-only" type="button" id="copy-button">
            <svg width="19" height="19" viewBox="0 0 24 24" aria-hidden="true"><rect x="8" y="8" width="13" height="13" rx="2"/><path d="M15 5V4a2 2 0 0 0-2-2H4a2 2 0 0 0-2 2v9a2 2 0 0 0 2 2h1"/></svg>
            <span id="copy-text" data-i18n="copy">링크 복사</span>
          </button>
        </div>
        <p id="copy-status" role="status" aria-live="polite" aria-atomic="true"></p>
      </div>
    </section>
    <section class="guide" aria-labelledby="guide-title">
      <h2 id="guide-title" data-i18n="guide">사용 방법</h2>
      <ul>
        <li id="web">
          <span class="symbol"><svg width="21" height="21" viewBox="0 0 24 24" aria-hidden="true"><rect x="2" y="4" width="20" height="16" rx="3"/><path d="M2 9h20M6 6.5h.1M9 6.5h.1"/></svg></span>
          <div><h3 data-i18n="web">웹에서 열기</h3><p data-i18n="webText">실행하기를 누르면 새 탭에서 앱이 열립니다. 별도의 설치 없이 바로 사용할 수 있어요.</p></div>
        </li>
        <li id="tips">
          <span class="symbol"><svg width="21" height="21" viewBox="0 0 24 24" aria-hidden="true"><path d="M8.5 17c0-3-3.5-4-3.5-8a7 7 0 0 1 14 0c0 4-3.5 5-3.5 8zM10 21h4m-2-4v-5m-2-2 2 2 2-2"/></svg></span>
          <div><h3 data-i18n="tips">이렇게 사용해 보세요</h3><p id="howto" dir="auto" lang="{{LANG}}">{{HOWTO}}</p></div>
        </li>
        <li>
          <span class="symbol"><svg width="21" height="21" viewBox="0 0 24 24" aria-hidden="true"><rect x="2" y="3" width="20" height="14" rx="2"/><path d="M8 21h8m-4-4v4"/></svg></span>
          <div><h3 data-i18n="pc">PC용 ZayApp에서 열기</h3><p data-i18n="pcText">아래 주소를 PC용 ZayApp의 주소창에 붙여 넣으세요.</p><code id="pc-address" dir="ltr">{{SITE}}</code></div>
        </li>
      </ul>
    </section>
  </main>
  <script>
  (() => {
    'use strict';
    const byId = id => document.getElementById(id);
    const address = byId('site-address'), copy = byId('copy-button'), status = byId('copy-status');
    const share = byId('share'), launch = byId('launch'), languages = byId('language');
    const title = byId('app-name').textContent, id = document.querySelector('main').dataset.app;
    const icon = byId('app-icon');
    byId('monogram').textContent = Array.from(title.trim())[0] || 'Z';
    icon.addEventListener('error', () => { icon.hidden = true; });
    if (icon.complete && !icon.naturalWidth) icon.hidden = true;
)ZAY"
u8R"ZAY(    if (!byId('howto').textContent.trim()) byId('tips').hidden = true;

    function projectURL() {
      try {
        const configured = byId('pc-address').textContent;
        const site = new URL(configured || location.href);
        if (!['http:', 'https:'].includes(site.protocol)) return '';
        site.search = site.hash = site.username = site.password = '';
        if (!configured) site.pathname = site.pathname.replace(/\/index\.html?$/i, '/');
        if (!site.pathname.endsWith('/')) site.pathname += '/';
        return site.href;
      } catch (_) { return ''; }
    }
    const site = projectURL();
    const publicLink = site ? site + 'index.html' : '';
    address.value = publicLink;
    byId('pc-address').textContent = site;
    if (!site) byId('pc-address').closest('li').hidden = true;
    if (site) {
      launch.href = 'https://zayapphome.com/?app=' + encodeURIComponent(id) + '&url=' + encodeURIComponent(site);
      byId('live').hidden = false;
      byId('address').classList.add('ready');
      copy.classList.remove('js-only');
      share.hidden = typeof navigator.share !== 'function';
    } else {
      launch.hidden = true;
      byId('address').hidden = true;
      byId('offline').hidden = false;
      byId('web').hidden = true;
    }

    const fields = document.querySelectorAll('[data-i18n]');
    const translations = {
      ko: {
        ...Object.fromEntries(Array.from(fields, el => [el.dataset.i18n, el.textContent])),
        language: '언어 선택', copied: '링크를 복사했습니다.', manual: '선택된 링크를 직접 복사해 주세요.'
      },
      en: {
        language: 'Choose language', share: 'Share', live: 'Web app', launch: 'Launch app',
        download: 'Download ZayApp for PC', address: 'App link', copy: 'Copy link',
        copied: 'Link copied.', manual: 'Copy the selected link manually.',
        offline: 'Open the published app link to launch or share this app in your browser.',
        guide: 'How to use this app', web: 'Open in a browser',
        webText: 'Select Launch app to open a new tab. You can use the app without installing anything.',
        tips: 'Getting started', pc: 'Open in ZayApp for PC',
        pcText: 'Paste the address below into the address bar in ZayApp for PC.'
      },
      ja: {
        language: '言語を選択', share: '共有', live: 'ウェブで利用可能', launch: '実行する',
        download: 'PC版ZayAppをダウンロード', address: 'アプリの共有リンク', copy: 'リンクをコピー',
        copied: 'リンクをコピーしました。', manual: '選択したリンクを手動でコピーしてください。',
        offline: '公開後にアプリのリンクを開くと、ブラウザーで起動や共有ができます。',
        guide: '使い方', web: 'ブラウザーで開く',
        webText: '「実行する」を押すと、新しいタブでアプリが開きます。インストールは不要です。',
        tips: 'はじめに', pc: 'PC版ZayAppで開く',
        pcText: '以下のアドレスをPC版ZayAppのアドレスバーに貼り付けてください。'
      }
    };
    const supported = value => ['ko','en','ja'].includes(value);
    let selected = new URLSearchParams(location.search).get('lang');
    if (!supported(selected)) {
      try { selected = localStorage.getItem('zayapp-site-language'); } catch (_) {}
    }
    if (!supported(selected)) selected = document.documentElement.lang;
    function setLanguage(lang) {
      selected = supported(lang) ? lang : 'ko';
      const labels = translations[selected];
      document.documentElement.lang = languages.value = selected;
      languages.setAttribute('aria-label', labels.language);
      for (const el of fields) el.textContent = labels[el.dataset.i18n];
      status.textContent = '';
    }
    setLanguage(selected);
    languages.classList.remove('js-only');
    languages.addEventListener('change', () => {
      setLanguage(languages.value);
      try { localStorage.setItem('zayapp-site-language', selected); } catch (_) {}
    });
    address.addEventListener('click', () => address.select());
    async function copySite() {
      if (!site) return;
      let copied = false;
      if (window.isSecureContext && navigator.clipboard) {
        try { await navigator.clipboard.writeText(publicLink); copied = true; } catch (_) {}
      }
      if (!copied) {
        address.focus();
        address.select();
        address.setSelectionRange(0, publicLink.length);
        try { copied = document.execCommand('copy'); } catch (_) {}
      }
      if (copied) copy.focus({preventScroll:true});
      status.textContent = translations[selected][copied ? 'copied' : 'manual'];
    }
    copy.addEventListener('click', copySite);
    share.addEventListener('click', async () => {
      if (!site) return;
      try { await navigator.share({title, url:publicLink}); }
      catch (error) { if (error.name !== 'AbortError') await copySite(); }
    });
  })();
  </script>
</body>
</html>
)ZAY";
} // namespace SitePage
