import * as React from "react"
import { motion, useReducedMotion } from "motion/react"
import {
  Activity,
  Binary,
  BookOpen,
  Check,
  Code2,
  Copy,
  Cpu,
  Download,
  FileCode2,
  FolderGit2,
  Layers,
  PackageCheck,
  Play,
  RefreshCw,
  Repeat,
  Search,
  ShieldCheck,
  Sparkles,
  Terminal,
  Zap,
} from "lucide-react"
import { AgentTrace, formatMs, type TraceSpan } from "@/components/ui/agent-trace"
import { TelegramBadge3D } from "@/components/TelegramBadge3D"
import {
  STDLIB_CATALOG,
  TACTICAL_PRESETS,
  checkEngineHealth,
  executePipeline,
  type EngineHealth,
  type NuLimitRunResult,
  type StdlibDoc,
} from "@/lib/nulimit-client"
import { cn } from "@/lib/utils"

type NavSection = "studio" | "stdlib" | "build"
type InspectorTab = "output" | "span" | "ast" | "audit"
type Lang = "fa" | "en"

const COPY = {
  fa: {
    studio: "استودیو اجرا و تریس",
    stdlib: "دستورات موتور",
    build: "بیلد نهایی EXE · VS Code",
    engineLive: "موتور پایتون متصل",
    engineFallback: "موتور داخلی مرورگر",
    runBtn: "اجرا و آنالیز تریس",
    runningBtn: "در حال اجرا...",
    exportTrace: "خروجی تریس JSON",
    saveScript: "ذخیره اسکریپت .nlp",
    loop: "تکرار خودکار",
    tokens: "نمایش واحدها",
    editorTitle: "ویرایشگر خط لوله NuLimitPy",
    shortcutHint: "Ctrl + Enter برای اجرای فوری",
    tabOutput: "خروجی نهایی",
    tabSpan: "بازرس مرحله (Span)",
    tabAst: "توکن‌ها و درخت AST",
    tabAudit: "آنالیز هوشمند کد",
    metricDuration: "زمان کل اجرا",
    metricSpans: "تعداد مراحل ثبت‌شده",
    metricComplexity: "امتیاز پیچیدگی AST",
    metricMode: "وضعیت موازی‌سازی",
    parallelActive: "چندرشته‌ای فعال (ThreadPool)",
    parallelSeq: "اجرای ترتیبی (Sequential)",
    selectSpanHint: "روی هر ردیف در تایم‌لاین بالا کلیک کنید تا ورودی، خروجی و گره AST آن بررسی شود.",
    inputSnap: "ورودی مرحله (Input)",
    outputSnap: "خروجی مرحله (Output)",
    searchStdlib: "جستجوی دستور، عملگر یا توضیح...",
    loadAndRun: "بارگذاری و اجرا در استودیو",
    buildHeadline: "آماده برای بیلد نهایی فایل اجرایی (.EXE) در VS Code",
    buildSub:
      "پروژه NuLimitPy به‌صورت یکپارچه شامل رابط گرافیکی تاریک، موتور مفسر پایتون بدون وابستگی خارجی و اسکریپت بسته‌بندی خودکار PyInstaller برای تولید تک‌فایل NuLimitPy.exe پیکربندی شده است.",
  },
  en: {
    studio: "Trace Studio",
    stdlib: "Engine Stdlib",
    build: "VS Code · .EXE Build",
    engineLive: "Python Engine Live",
    engineFallback: "Browser Engine",
    runBtn: "Run & Trace",
    runningBtn: "Tracing...",
    exportTrace: "Export Trace JSON",
    saveScript: "Save .nlp",
    loop: "Loop",
    tokens: "Tokens",
    editorTitle: "NuLimitPy Pipeline Editor",
    shortcutHint: "Ctrl + Enter to execute",
    tabOutput: "Console Output",
    tabSpan: "Span Inspector",
    tabAst: "Lexer & AST",
    tabAudit: "Static Audit",
    metricDuration: "Total Duration",
    metricSpans: "Recorded Spans",
    metricComplexity: "AST Complexity",
    metricMode: "Execution Topology",
    parallelActive: "Multi-Thread Pool",
    parallelSeq: "Sequential Chain",
    selectSpanHint: "Click any span row in the timeline above to inspect its input, output, and AST node.",
    inputSnap: "Stage Input Snapshot",
    outputSnap: "Stage Output Snapshot",
    searchStdlib: "Filter stdlib functions or operators...",
    loadAndRun: "Load & Run in Studio",
    buildHeadline: "Ready for Final Standalone .EXE Build in VS Code",
    buildSub:
      "NuLimitPy bundles this tactical React/Tailwind trace interface together with the zero-dependency Python AST interpreter into a single standalone NuLimitPy.exe binary via PyInstaller.",
  },
} as const

export default function App() {
  const reduceMotion = useReducedMotion()
  const [lang, setLang] = React.useState<Lang>("fa")
  const [nav, setNav] = React.useState<NavSection>("studio")
  const [inspectorTab, setInspectorTab] = React.useState<InspectorTab>("output")

  const [activePresetId, setActivePresetId] = React.useState<string>(TACTICAL_PRESETS[0].id)
  const [code, setCode] = React.useState<string>(TACTICAL_PRESETS[0].code)
  const [runResult, setRunResult] = React.useState<NuLimitRunResult | null>(null)
  const [selectedSpan, setSelectedSpan] = React.useState<TraceSpan | null>(null)
  const [isRunning, setIsRunning] = React.useState<boolean>(false)

  const [speed, setSpeed] = React.useState<number>(1)
  const [loop, setLoop] = React.useState<boolean>(false)
  const [showTokens, setShowTokens] = React.useState<boolean>(true)
  const [autoPlay, setAutoPlay] = React.useState<boolean>(true)

  const [health, setHealth] = React.useState<EngineHealth | null>(null)
  const [stdlibQuery, setStdlibQuery] = React.useState<string>("")
  const [stdlibCat, setStdlibCat] = React.useState<string>("all")
  const [copiedKey, setCopiedKey] = React.useState<string | null>(null)

  const t = COPY[lang]
  const isRtl = lang === "fa"

  const runCode = React.useCallback(async (sourceCode: string, staticRef?: NuLimitRunResult) => {
    if (staticRef) {
      setAutoPlay(false)
      setRunResult(staticRef)
      setSelectedSpan(staticRef.spans.find((s) => s.status === "error") ?? staticRef.spans[0] ?? null)
      return
    }
    setIsRunning(true)
    setAutoPlay(true)
    try {
      const res = await executePipeline(sourceCode)
      setRunResult(res)
      const preferred =
        res.spans.find((s) => s.status === "error") ??
        res.spans[res.spans.length - 1] ??
        res.spans[0] ??
        null
      setSelectedSpan(preferred)
    } finally {
      setIsRunning(false)
    }
  }, [])

  React.useEffect(() => {
    checkEngineHealth().then(setHealth)
    runCode(TACTICAL_PRESETS[0].code)

    const ping = () => {
      fetch("/api/heartbeat", { method: "GET", cache: "no-store" }).catch(() => {})
    }
    ping()
    const timer = window.setInterval(ping, 4000)
    const onUnload = () => {
      navigator.sendBeacon?.("/api/shutdown", "1")
    }
    window.addEventListener("pagehide", onUnload)
    return () => {
      window.clearInterval(timer)
      window.removeEventListener("pagehide", onUnload)
    }
  }, [runCode])

  const handlePresetClick = (presetId: string) => {
    const found = TACTICAL_PRESETS.find((p) => p.id === presetId)
    if (!found) return
    setActivePresetId(found.id)
    setCode(found.code)
    runCode(found.code, found.staticReferenceRun)
  }

  const handleLoadStdlibExample = (doc: StdlibDoc) => {
    setCode(doc.example)
    setActivePresetId("")
    setNav("studio")
    runCode(doc.example)
  }

  const copyText = (key: string, value: string) => {
    navigator.clipboard?.writeText(value)
    setCopiedKey(key)
    window.setTimeout(() => setCopiedKey((prev) => (prev === key ? null : prev)), 1800)
  }

  const downloadBlob = (filename: string, content: string, mime: string) => {
    const blob = new Blob([content], { type: mime })
    const url = URL.createObjectURL(blob)
    const a = document.createElement("a")
    a.href = url
    a.download = filename
    a.click()
    URL.revokeObjectURL(url)
  }

  const handleEditorKeyDown = (e: React.KeyboardEvent<HTMLTextAreaElement>) => {
    if ((e.ctrlKey || e.metaKey) && e.key === "Enter") {
      e.preventDefault()
      runCode(code)
      return
    }
    if (e.key === "Tab") {
      e.preventDefault()
      const target = e.currentTarget
      const start = target.selectionStart
      const end = target.selectionEnd
      const updated = code.slice(0, start) + "  " + code.slice(end)
      setCode(updated)
      requestAnimationFrame(() => {
        target.selectionStart = target.selectionEnd = start + 2
      })
    }
  }

  const lineCount = React.useMemo(() => Math.max(1, code.split("\n").length), [code])

  const filteredStdlib = React.useMemo(() => {
    const q = stdlibQuery.trim().toLowerCase()
    return STDLIB_CATALOG.filter((item) => {
      if (stdlibCat !== "all" && item.category !== stdlibCat) return false
      if (!q) return true
      return (
        item.name.toLowerCase().includes(q) ||
        item.signature.toLowerCase().includes(q) ||
        item.descEn.toLowerCase().includes(q) ||
        item.descFa.includes(q)
      )
    })
  }, [stdlibQuery, stdlibCat])

  const enterAnim = (delay = 0) =>
    reduceMotion
      ? {}
      : {
          initial: { opacity: 0, y: 10 },
          animate: { opacity: 1, y: 0 },
          transition: { duration: 0.35, delay, ease: [0.22, 1, 0.36, 1] as const },
        }

  return (
    <div className="min-h-screen bg-[#090a0d] text-[#eceef3] flex flex-col">
      {/* Top Tactical Menu Bar */}
      <header className="sticky top-0 z-30 border-b border-[#232630] bg-[#0c0d11]/90 backdrop-blur-xl">
        <div className="mx-auto flex max-w-[1440px] flex-wrap items-center justify-between gap-3 px-4 py-2.5 sm:px-6">
          {/* Brand Identity + 3D Embossed Telegram Badge */}
          <div className="flex items-center gap-3" dir="ltr">
            <div className="flex items-center gap-2.5">
              <div className="flex size-8 items-center justify-center rounded-lg border border-white/10 bg-gradient-to-b from-[#1e222d] to-[#12141b] shadow-inner">
                <Terminal className="size-4 text-sky-400" />
              </div>
              <div className="flex flex-col">
                <div className="flex items-center gap-2">
                  <span className="font-mono text-[16px] font-bold tracking-tight text-white">
                    NuLimitPy
                  </span>
                  <span className="rounded border border-sky-400/25 bg-sky-400/10 px-1.5 py-0.5 font-mono text-[10px] font-medium text-sky-300">
                    v2.0
                  </span>
                </div>
                <span className="text-[10px] font-mono text-[#7f8594] leading-none">
                  Tactical Pipeline &amp; Trace IDE
                </span>
              </div>
            </div>

            {/* 3D Embossed Telegram Icon with Subtle Glowing Halo right beside NuLimitPy */}
            <div className="h-5 w-px bg-[#232630] mx-0.5" aria-hidden="true" />
            <TelegramBadge3D showHandle />
          </div>

          {/* Center Navigation Tabs */}
          <nav
            aria-label="Primary sections"
            dir={isRtl ? "rtl" : "ltr"}
            className="flex items-center gap-1 rounded-lg border border-[#232630] bg-[#121317] p-1"
          >
            <button
              type="button"
              onClick={() => setNav("studio")}
              className={cn(
                "flex cursor-pointer items-center gap-1.5 rounded-md px-3 py-1.5 text-xs font-medium transition-colors",
                nav === "studio"
                  ? "bg-[#e4e7ee] text-[#090a0d] shadow-sm"
                  : "text-[#8b91a1] hover:bg-white/5 hover:text-white"
              )}
            >
              <Activity className="size-3.5" />
              <span>{t.studio}</span>
            </button>
            <button
              type="button"
              onClick={() => setNav("stdlib")}
              className={cn(
                "flex cursor-pointer items-center gap-1.5 rounded-md px-3 py-1.5 text-xs font-medium transition-colors",
                nav === "stdlib"
                  ? "bg-[#e4e7ee] text-[#090a0d] shadow-sm"
                  : "text-[#8b91a1] hover:bg-white/5 hover:text-white"
              )}
            >
              <BookOpen className="size-3.5" />
              <span>{t.stdlib}</span>
            </button>
            <button
              type="button"
              onClick={() => setNav("build")}
              className={cn(
                "flex cursor-pointer items-center gap-1.5 rounded-md px-3 py-1.5 text-xs font-medium transition-colors",
                nav === "build"
                  ? "bg-[#e4e7ee] text-[#090a0d] shadow-sm"
                  : "text-[#8b91a1] hover:bg-white/5 hover:text-white"
              )}
            >
              <PackageCheck className="size-3.5" />
              <span>{t.build}</span>
            </button>
          </nav>

          {/* Right Engine Status & Language Toggle */}
          <div className="flex items-center gap-2" dir="ltr">
            <div
              title={
                health?.connected
                  ? `Python ${health.python} · ${health.platform}`
                  : "Running client-side engine fallback"
              }
              className="hidden sm:inline-flex items-center gap-2 rounded-full border border-[#232630] bg-[#121317] px-2.5 py-1 text-[11px] font-mono text-[#9ca2b2]"
            >
              <span
                className={cn(
                  "size-1.5 rounded-full",
                  health?.connected ? "bg-emerald-400 shadow-[0_0_8px_rgba(52,211,153,0.7)]" : "bg-amber-400"
                )}
              />
              <span>{health?.connected ? `Py ${health.python} · Live` : t.engineFallback}</span>
            </div>

            <button
              type="button"
              onClick={() => setLang((prev) => (prev === "fa" ? "en" : "fa"))}
              className="cursor-pointer rounded-lg border border-[#232630] bg-[#121317] px-2.5 py-1 font-mono text-[11px] font-medium text-[#cfd4e0] transition-colors hover:border-sky-400/40 hover:text-white"
            >
              {lang === "fa" ? "EN" : "فارسی"}
            </button>
          </div>
        </div>
      </header>

      {/* Main Content */}
      <main className="mx-auto w-full max-w-[1440px] flex-1 px-4 py-5 sm:px-6">
        {nav === "studio" && (
          <motion.div {...enterAnim(0)} className="flex flex-col gap-5">
            {/* Tactical Presets Bar */}
            <section aria-label="Tactical presets" dir={isRtl ? "rtl" : "ltr"}>
              <div className="grid grid-cols-1 gap-2 sm:grid-cols-2 lg:grid-cols-6">
                {TACTICAL_PRESETS.map((preset) => {
                  const active = activePresetId === preset.id
                  return (
                    <button
                      key={preset.id}
                      type="button"
                      onClick={() => handlePresetClick(preset.id)}
                      className={cn(
                        "group flex cursor-pointer flex-col justify-between rounded-xl border p-2.5 text-start transition-all",
                        active
                          ? "border-sky-400/45 bg-[#151923] shadow-[0_0_20px_rgba(56,189,248,0.08)]"
                          : "border-[#232630] bg-[#121317] hover:border-[#343949] hover:bg-[#15171d]"
                      )}
                    >
                      <div className="flex w-full items-center justify-between gap-1" dir="ltr">
                        <span
                          className={cn(
                            "font-mono text-[10px] font-semibold tracking-wider",
                            active ? "text-sky-300" : "text-[#7f8594]"
                          )}
                        >
                          {preset.badge}
                        </span>
                        {active && <span className="size-1.5 rounded-full bg-sky-400" />}
                      </div>
                      <p className="mt-1.5 line-clamp-1 text-xs font-semibold text-[#eceef3]">
                        {lang === "fa" ? preset.titleFa : preset.titleEn}
                      </p>
                      <p className="mt-0.5 line-clamp-2 text-[11px] leading-relaxed text-[#7f8594]">
                        {lang === "fa" ? preset.descFa : preset.descEn}
                      </p>
                    </button>
                  )
                })}
              </div>
            </section>

            {/* Primary Workspace Split: Pipeline Editor (Left) + Live AgentTrace Waterfall (Right) */}
            <div className="grid grid-cols-1 gap-5 xl:grid-cols-12">
              {/* Editor Column */}
              <div className="flex flex-col rounded-xl border border-[#232630] bg-[#121317] shadow-xl shadow-black/40 xl:col-span-5">
                <div
                  dir={isRtl ? "rtl" : "ltr"}
                  className="flex flex-wrap items-center justify-between gap-2 border-b border-[#232630] px-3.5 py-2.5"
                >
                  <div className="flex items-center gap-2">
                    <Code2 className="size-4 text-sky-400" />
                    <span className="text-xs font-semibold text-[#eceef3]">{t.editorTitle}</span>
                  </div>
                  <div className="flex items-center gap-1.5" dir="ltr">
                    <button
                      type="button"
                      onClick={() => downloadBlob("pipeline.nlp", code, "text/plain;charset=utf-8")}
                      title={t.saveScript}
                      className="inline-flex cursor-pointer items-center gap-1 rounded-md border border-[#272b36] bg-[#181a20] px-2 py-1 font-mono text-[11px] text-[#9ca2b2] transition-colors hover:border-[#3b4152] hover:text-white"
                    >
                      <Download className="size-3" />
                      <span>.nlp</span>
                    </button>
                    <button
                      type="button"
                      disabled={isRunning}
                      onClick={() => {
                        setActivePresetId("")
                        runCode(code)
                      }}
                      className="inline-flex cursor-pointer items-center gap-1.5 rounded-md bg-[#e4e7ee] px-3 py-1 font-mono text-xs font-semibold text-[#090a0d] shadow-sm transition-all hover:bg-white active:scale-[0.98] disabled:opacity-50"
                    >
                      {isRunning ? (
                        <RefreshCw className="size-3.5 animate-spin" />
                      ) : (
                        <Play className="size-3.5 fill-current" />
                      )}
                      <span>{isRunning ? t.runningBtn : t.runBtn}</span>
                    </button>
                  </div>
                </div>

                {/* Monospace Code Surface (Always LTR) */}
                <div dir="ltr" className="relative flex flex-1 min-h-[260px] font-mono text-[12.5px] leading-6">
                  <div
                    aria-hidden="true"
                    className="select-none border-r border-[#1e212a] bg-[#0e0f13] px-3 py-3 text-right text-[11px] leading-6 text-[#555b69] tabular-nums"
                  >
                    {Array.from({ length: lineCount }, (_, idx) => (
                      <div key={idx + 1}>{idx + 1}</div>
                    ))}
                  </div>
                  <textarea
                    value={code}
                    onChange={(e) => setCode(e.target.value)}
                    onKeyDown={handleEditorKeyDown}
                    spellCheck={false}
                    aria-label="NuLimitPy script source code"
                    className="w-full flex-1 resize-none bg-transparent p-3 text-[#e8ecf4] caret-sky-400 outline-none placeholder:text-[#525866]"
                  />
                </div>

                <div
                  dir={isRtl ? "rtl" : "ltr"}
                  className="flex items-center justify-between border-t border-[#232630] bg-[#0e1014] px-3.5 py-2 text-[11px] text-[#7f8594]"
                >
                  <span>{t.shortcutHint}</span>
                  <span dir="ltr" className="font-mono tabular-nums">
                    {lineCount} ln · {code.length} ch
                  </span>
                </div>
              </div>

              {/* AgentTrace Waterfall Column */}
              <div className="flex flex-col gap-2.5 xl:col-span-7" dir="ltr">
                {/* Trace Controls Strip */}
                <div className="flex flex-wrap items-center justify-between gap-2 rounded-xl border border-[#232630] bg-[#121317] px-3.5 py-2">
                  <div className="flex items-center gap-1.5">
                    <span className="font-mono text-[11px] text-[#7f8594] mr-1">SPEED</span>
                    {[0.5, 1, 2].map((s) => (
                      <button
                        key={s}
                        type="button"
                        onClick={() => setSpeed(s)}
                        className={cn(
                          "cursor-pointer rounded border px-2 py-0.5 font-mono text-[11px] tabular-nums transition-colors",
                          speed === s
                            ? "border-white/30 bg-white/15 text-white"
                            : "border-transparent text-[#7f8594] hover:text-white"
                        )}
                      >
                        {s}×
                      </button>
                    ))}
                  </div>

                  <div className="flex items-center gap-2">
                    <button
                      type="button"
                      onClick={() => setLoop((v) => !v)}
                      className={cn(
                        "inline-flex cursor-pointer items-center gap-1 rounded-md border px-2 py-1 font-mono text-[11px] transition-colors",
                        loop
                          ? "border-sky-400/40 bg-sky-400/10 text-sky-300"
                          : "border-[#272b36] text-[#7f8594] hover:text-white"
                      )}
                    >
                      <Repeat className="size-3" />
                      <span>{t.loop}</span>
                    </button>

                    <button
                      type="button"
                      onClick={() => setShowTokens((v) => !v)}
                      className={cn(
                        "inline-flex cursor-pointer items-center gap-1 rounded-md border px-2 py-1 font-mono text-[11px] transition-colors",
                        showTokens
                          ? "border-sky-400/40 bg-sky-400/10 text-sky-300"
                          : "border-[#272b36] text-[#7f8594] hover:text-white"
                      )}
                    >
                      <Cpu className="size-3" />
                      <span>{t.tokens}</span>
                    </button>

                    {runResult && (
                      <button
                        type="button"
                        onClick={() =>
                          downloadBlob(
                            `${runResult.runId}-trace.json`,
                            JSON.stringify(runResult, null, 2),
                            "application/json"
                          )
                        }
                        className="inline-flex cursor-pointer items-center gap-1 rounded-md border border-[#272b36] bg-[#181a20] px-2.5 py-1 font-mono text-[11px] text-[#cfd4e0] transition-colors hover:border-[#3b4152] hover:text-white"
                      >
                        <Download className="size-3" />
                        <span>{t.exportTrace}</span>
                      </button>
                    )}
                  </div>
                </div>

                {/* Live AgentTrace Component */}
                {runResult && (
                  <AgentTrace
                    spans={runResult.spans}
                    duration={runResult.durationMs}
                    runId={runResult.runId}
                    model={runResult.engine}
                    defaultTime={autoPlay ? 0 : runResult.durationMs * 0.65}
                    autoPlay={autoPlay}
                    loop={loop}
                    speed={speed}
                    showRuler
                    showTransport
                    showTokens={showTokens}
                    selectedSpanId={selectedSpan?.id ?? null}
                    onSpanSelect={(span) => {
                      setSelectedSpan(span)
                      setInspectorTab("span")
                    }}
                  />
                )}
              </div>
            </div>

            {/* KPI Telemetry Cards */}
            {runResult && (
              <div
                dir={isRtl ? "rtl" : "ltr"}
                className="grid grid-cols-2 gap-3 sm:grid-cols-4"
              >
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricDuration}</span>
                  <p dir="ltr" className="mt-1 font-mono text-lg font-semibold text-white tabular-nums text-start">
                    {formatMs(runResult.durationMs)}
                  </p>
                </div>
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricSpans}</span>
                  <p dir="ltr" className="mt-1 font-mono text-lg font-semibold text-white tabular-nums text-start">
                    {runResult.spans.length} spans
                  </p>
                </div>
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricComplexity}</span>
                  <p dir="ltr" className="mt-1 font-mono text-lg font-semibold text-sky-300 tabular-nums text-start">
                    {runResult.analysis?.complexityScore ?? 0} pts
                  </p>
                </div>
                <div className="rounded-xl border border-[#232630] bg-[#121317] px-4 py-3">
                  <span className="text-[11px] text-[#7f8594]">{t.metricMode}</span>
                  <p className="mt-1 flex items-center gap-1.5 text-xs font-semibold text-[#eceef3]">
                    <Layers className="size-3.5 text-sky-400 shrink-0" />
                    <span>
                      {runResult.analysis?.parallelized ? t.parallelActive : t.parallelSeq}
                    </span>
                  </p>
                </div>
              </div>
            )}

            {/* 4-Tab Forensic Inspector Panel */}
            {runResult && (
              <section className="overflow-hidden rounded-xl border border-[#232630] bg-[#121317] shadow-xl shadow-black/30">
                <div
                  dir={isRtl ? "rtl" : "ltr"}
                  className="flex flex-wrap items-center gap-1 border-b border-[#232630] bg-[#0f1015] px-3 py-2"
                >
                  {(
                    [
                      { id: "output", label: t.tabOutput, icon: Terminal },
                      { id: "span", label: t.tabSpan, icon: Zap },
                      { id: "ast", label: t.tabAst, icon: Binary },
                      { id: "audit", label: t.tabAudit, icon: ShieldCheck },
                    ] as const
                  ).map((tab) => {
                    const Icon = tab.icon
                    const active = inspectorTab === tab.id
                    return (
                      <button
                        key={tab.id}
                        type="button"
                        onClick={() => setInspectorTab(tab.id)}
                        className={cn(
                          "inline-flex cursor-pointer items-center gap-1.5 rounded-lg px-3 py-1.5 text-xs font-medium transition-colors",
                          active
                            ? "bg-[#1d2029] text-white border border-white/10"
                            : "text-[#7f8594] hover:text-white"
                        )}
                      >
                        <Icon className="size-3.5 text-sky-400" />
                        <span>{tab.label}</span>
                      </button>
                    )
                  })}
                </div>

                <div className="p-4">
                  {/* Tab 1: Console Output */}
                  {inspectorTab === "output" && (
                    <div dir="ltr">
                      {runResult.error ? (
                        <div className="rounded-lg border border-[#e55353]/40 bg-[#e55353]/10 p-3.5 font-mono text-xs text-[#fca5a5]">
                          {runResult.error}
                        </div>
                      ) : (
                        <pre className="max-h-[320px] overflow-auto rounded-lg border border-[#1f222c] bg-[#0b0c10] p-3.5 font-mono text-xs leading-relaxed text-[#e4e7ee]">
                          {typeof runResult.output === "string"
                            ? runResult.output
                            : JSON.stringify(runResult.output, null, 2)}
                        </pre>
                      )}
                    </div>
                  )}

                  {/* Tab 2: Selected Span Forensics */}
                  {inspectorTab === "span" && (
                    <div className="flex flex-col gap-3">
                      <p dir={isRtl ? "rtl" : "ltr"} className="text-xs text-[#7f8594]">
                        {t.selectSpanHint}
                      </p>
                      {selectedSpan && (
                        <div dir="ltr" className="grid grid-cols-1 gap-3 lg:grid-cols-3">
                          <div className="rounded-lg border border-[#222530] bg-[#0c0d11] p-3.5 font-mono text-xs">
                            <div className="flex items-center justify-between border-b border-[#1d2029] pb-2">
                              <span className="font-semibold text-white">{selectedSpan.label}</span>
                              <span
                                className={cn(
                                  "rounded px-1.5 py-0.5 text-[10px]",
                                  selectedSpan.status === "error"
                                    ? "bg-[#e55353]/20 text-[#fca5a5]"
                                    : "bg-emerald-500/15 text-emerald-300"
                                )}
                              >
                                {selectedSpan.status ?? "ok"}
                              </span>
                            </div>
                            <dl className="mt-2.5 space-y-1.5 text-[11px]">
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">Kind</dt>
                                <dd className="text-[#dce0ea]">{selectedSpan.kind ?? "tool"}</dd>
                              </div>
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">Window</dt>
                                <dd className="tabular-nums text-[#dce0ea]">
                                  {formatMs(selectedSpan.start)} → {formatMs(selectedSpan.end)}
                                </dd>
                              </div>
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">Net Duration</dt>
                                <dd className="tabular-nums text-sky-300">
                                  {formatMs(Math.max(0, selectedSpan.end - selectedSpan.start))}
                                </dd>
                              </div>
                              <div className="flex justify-between">
                                <dt className="text-[#7f8594]">AST Node</dt>
                                <dd className="text-[#dce0ea]">{selectedSpan.astNode ?? "PipelineStage"}</dd>
                              </div>
                            </dl>
                          </div>

                          <div className="rounded-lg border border-[#222530] bg-[#0c0d11] p-3.5">
                            <span className="block font-mono text-[11px] font-medium text-[#7f8594]">
                              {t.inputSnap}
                            </span>
                            <pre className="mt-2 max-h-32 overflow-auto font-mono text-xs text-[#cfd4e0] whitespace-pre-wrap">
                              {selectedSpan.inputPreview ?? "(none)"}
                            </pre>
                          </div>

                          <div className="rounded-lg border border-[#222530] bg-[#0c0d11] p-3.5">
                            <span className="block font-mono text-[11px] font-medium text-[#7f8594]">
                              {t.outputSnap}
                            </span>
                            <pre className="mt-2 max-h-32 overflow-auto font-mono text-xs text-sky-200 whitespace-pre-wrap">
                              {selectedSpan.outputPreview ?? selectedSpan.detail ?? "(none)"}
                            </pre>
                          </div>
                        </div>
                      )}
                    </div>
                  )}

                  {/* Tab 3: Lexer Tokens & Parser AST */}
                  {inspectorTab === "ast" && (
                    <div dir="ltr" className="grid grid-cols-1 gap-4 lg:grid-cols-2">
                      <div>
                        <span className="mb-2 block font-mono text-[11px] font-semibold text-[#8c92a4]">
                          LEXER STREAM ({runResult.tokens.length} TOKENS)
                        </span>
                        <div className="flex max-h-[260px] flex-wrap gap-1.5 overflow-auto rounded-lg border border-[#1f222c] bg-[#0b0c10] p-3">
                          {runResult.tokens.length === 0 ? (
                            <span className="font-mono text-xs text-[#697080]">
                              Run a live script in the editor to inspect lexical tokens.
                            </span>
                          ) : (
                            runResult.tokens.map((tk, idx) => (
                              <span
                                key={`${idx}-${tk.line}-${tk.col}`}
                                title={`Line ${tk.line}, Col ${tk.col}`}
                                className="inline-flex items-center gap-1 rounded border border-[#262a36] bg-[#14161d] px-1.5 py-0.5 font-mono text-[11px]"
                              >
                                <span className="text-sky-400">{tk.kind}</span>
                                {tk.kind !== "NL" && (
                                  <span className="text-[#dce0ea]">{tk.value}</span>
                                )}
                              </span>
                            ))
                          )}
                        </div>
                      </div>
                      <div>
                        <span className="mb-2 block font-mono text-[11px] font-semibold text-[#8c92a4]">
                          PARSER ABSTRACT SYNTAX TREE (AST)
                        </span>
                        <pre className="max-h-[260px] overflow-auto rounded-lg border border-[#1f222c] bg-[#0b0c10] p-3 font-mono text-[11.5px] leading-relaxed text-[#cfd4e0]">
                          {JSON.stringify(runResult.ast, null, 2)}
                        </pre>
                      </div>
                    </div>
                  )}

                  {/* Tab 4: Static Code Intelligence */}
                  {inspectorTab === "audit" && runResult.analysis && (
                    <div dir={isRtl ? "rtl" : "ltr"} className="space-y-3">
                      <div className="grid grid-cols-2 gap-2.5 sm:grid-cols-4" dir="ltr">
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">STATEMENTS</span>
                          <span className="text-base font-semibold text-white">
                            {runResult.analysis.statementCount}
                          </span>
                        </div>
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">MAX PIPE DEPTH</span>
                          <span className="text-base font-semibold text-white">
                            {runResult.analysis.maxChainDepth}
                          </span>
                        </div>
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">INLINE LAMBDAS</span>
                          <span className="text-base font-semibold text-white">
                            {runResult.analysis.lambdaCount}
                          </span>
                        </div>
                        <div className="rounded-lg border border-[#20232d] bg-[#0b0c10] p-3 font-mono text-xs">
                          <span className="text-[#7f8594] block text-[10px]">BINDINGS (LET)</span>
                          <span className="text-xs font-semibold text-sky-300 truncate block mt-0.5">
                            {runResult.analysis.bindings.length
                              ? runResult.analysis.bindings.join(", ")
                              : "none"}
                          </span>
                        </div>
                      </div>

                      <div className="space-y-2" dir="ltr">
                        {runResult.analysis.hints.map((h, i) => (
                          <div
                            key={i}
                            className="flex items-start gap-2.5 rounded-lg border border-[#232630] bg-[#0c0d11] px-3.5 py-2.5 font-mono text-xs"
                          >
                            <Sparkles
                              className={cn(
                                "mt-0.5 size-3.5 shrink-0",
                                h.level === "warn"
                                  ? "text-amber-400"
                                  : h.level === "tip"
                                    ? "text-sky-400"
                                    : "text-emerald-400"
                              )}
                            />
                            <span className="text-[#d6dae4]">{h.message}</span>
                          </div>
                        ))}
                      </div>
                    </div>
                  )}
                </div>
              </section>
            )}
          </motion.div>
        )}

        {/* Section 2: Interactive Engine Stdlib Reference */}
        {nav === "stdlib" && (
          <motion.div {...enterAnim(0)} className="space-y-4" dir={isRtl ? "rtl" : "ltr"}>
            <div className="flex flex-wrap items-center justify-between gap-3 rounded-xl border border-[#232630] bg-[#121317] p-4">
              <div className="relative flex-1 min-w-[240px]">
                <Search className="pointer-events-none absolute top-1/2 left-3 size-4 -translate-y-1/2 text-[#7f8594]" />
                <input
                  type="text"
                  value={stdlibQuery}
                  onChange={(e) => setStdlibQuery(e.target.value)}
                  placeholder={t.searchStdlib}
                  className="w-full rounded-lg border border-[#272b36] bg-[#0c0d11] py-2 pr-3 pl-9 text-xs text-white outline-none focus:border-sky-400/50"
                />
              </div>
              <div className="flex flex-wrap items-center gap-1.5" dir="ltr">
                {["all", "operator", "parallel", "io", "transform", "analytics", "resilience"].map((cat) => (
                  <button
                    key={cat}
                    type="button"
                    onClick={() => setStdlibCat(cat)}
                    className={cn(
                      "cursor-pointer rounded-md border px-2.5 py-1 font-mono text-[11px] capitalize transition-colors",
                      stdlibCat === cat
                        ? "border-sky-400/40 bg-sky-400/15 text-sky-200"
                        : "border-[#252834] bg-[#0d0f14] text-[#7f8594] hover:text-white"
                    )}
                  >
                    {cat}
                  </button>
                ))}
              </div>
            </div>

            <div className="grid grid-cols-1 gap-3.5 md:grid-cols-2 xl:grid-cols-3">
              {filteredStdlib.map((doc) => (
                <div
                  key={doc.name}
                  className="flex flex-col justify-between rounded-xl border border-[#232630] bg-[#121317] p-4 transition-colors hover:border-[#343949]"
                >
                  <div>
                    <div className="flex items-center justify-between gap-2" dir="ltr">
                      <span className="font-mono text-sm font-bold text-white">{doc.name}</span>
                      <span className="rounded border border-[#2b303d] bg-[#181b23] px-2 py-0.5 font-mono text-[10px] uppercase text-sky-300">
                        {doc.category}
                      </span>
                    </div>
                    <code
                      dir="ltr"
                      className="mt-2 block rounded border border-[#1e212b] bg-[#0b0c10] px-2.5 py-1.5 font-mono text-[11px] text-[#cfd4e0]"
                    >
                      {doc.signature}
                    </code>
                    <p className="mt-2.5 text-xs leading-relaxed text-[#9ca2b2]">
                      {lang === "fa" ? doc.descFa : doc.descEn}
                    </p>
                  </div>

                  <div className="mt-4 space-y-2.5" dir="ltr">
                    <pre className="overflow-x-auto rounded-lg border border-[#1c1f28] bg-[#0a0b0e] p-2.5 font-mono text-[11px] text-sky-200">
                      {doc.example}
                    </pre>
                    <button
                      type="button"
                      onClick={() => handleLoadStdlibExample(doc)}
                      className="flex w-full cursor-pointer items-center justify-center gap-1.5 rounded-lg bg-[#e4e7ee] py-1.5 text-xs font-semibold text-[#090a0d] transition-colors hover:bg-white"
                    >
                      <Play className="size-3 fill-current" />
                      <span>{t.loadAndRun}</span>
                    </button>
                  </div>
                </div>
              ))}
            </div>
          </motion.div>
        )}

        {/* Section 3: VS Code & Standalone .EXE Build Pipeline */}
        {nav === "build" && (
          <motion.div {...enterAnim(0)} className="space-y-5" dir={isRtl ? "rtl" : "ltr"}>
            <div className="rounded-xl border border-[#232630] bg-[#121317] p-6">
              <div className="flex flex-wrap items-start justify-between gap-4">
                <div className="max-w-3xl">
                  <span
                    dir="ltr"
                    className="inline-flex items-center gap-1.5 rounded-full border border-sky-400/30 bg-sky-400/10 px-3 py-1 font-mono text-[11px] text-sky-300"
                  >
                    <PackageCheck className="size-3.5" />
                    NuLimitPy.exe · VS Code Ready
                  </span>
                  <h2 className="mt-3 text-xl font-bold text-white sm:text-2xl">{t.buildHeadline}</h2>
                  <p className="mt-2 text-sm leading-relaxed text-[#9ca2b2]">{t.buildSub}</p>
                  <div className="mt-4 flex flex-wrap items-center gap-2.5" dir="ltr">
                    <a
                      href="/api/installer-ps1"
                      download="Setup-NuLimitPy.ps1"
                      className="inline-flex items-center gap-2 rounded-lg bg-[#e4e7ee] px-3.5 py-2 font-mono text-xs font-semibold text-[#090a0d] shadow-sm transition-colors hover:bg-white"
                    >
                      <Download className="size-3.5" />
                      <span>Download Setup-NuLimitPy.ps1 (PowerShell Auto-Builder + ZIP)</span>
                    </a>
                  </div>
                </div>
                <TelegramBadge3D showHandle />
              </div>

              <div className="mt-6 grid grid-cols-1 gap-4 md:grid-cols-3" dir="ltr">
                {[
                  {
                    step: "STEP 01 · VS CODE SHORTCUT",
                    title: "One-Key Build inside VS Code",
                    desc: "Open this project folder in VS Code and press Ctrl+Shift+B. `.vscode/tasks.json` runs the default build task automatically.",
                    cmd: "Ctrl + Shift + B  →  NuLimitPy: Build Final .EXE",
                  },
                  {
                    step: "STEP 02 · AUTOMATED CLI BUILD",
                    title: "Cross-Platform Python Builder",
                    desc: "Generates `assets/nulimitpy.ico`, compiles Vite UI into `dist/`, and packages `release/NuLimitPy.exe` via PyInstaller.",
                    cmd: "python scripts/build_exe.py",
                  },
                  {
                    step: "STEP 03 · WINDOWS BATCH LAUNCHER",
                    title: "One-Click Windows .BAT",
                    desc: "On Windows 10/11, double-click `build_exe.bat` or run it in VS Code Terminal to produce the standalone desktop `.exe`.",
                    cmd: ".\\build_exe.bat",
                  },
                ].map((card) => (
                  <div
                    key={card.step}
                    className="flex flex-col justify-between rounded-xl border border-[#252834] bg-[#0c0d11] p-4"
                  >
                    <div>
                      <span className="font-mono text-[10px] font-semibold text-sky-400">{card.step}</span>
                      <h3 className="mt-1.5 text-sm font-semibold text-white">{card.title}</h3>
                      <p className="mt-1.5 text-xs leading-relaxed text-[#888f9f]">{card.desc}</p>
                    </div>
                    <div className="mt-4 flex items-center justify-between gap-2 rounded-lg border border-[#1f222d] bg-[#12141b] px-3 py-2 font-mono text-[11px] text-[#e4e7ee]">
                      <span className="truncate">{card.cmd}</span>
                      <button
                        type="button"
                        onClick={() => copyText(card.step, card.cmd)}
                        aria-label="Copy command"
                        className="cursor-pointer text-[#7f8594] hover:text-white"
                      >
                        {copiedKey === card.step ? (
                          <Check className="size-3.5 text-emerald-400" />
                        ) : (
                          <Copy className="size-3.5" />
                        )}
                      </button>
                    </div>
                  </div>
                ))}
              </div>

              {/* Project Architecture Map */}
              <div className="mt-6 rounded-xl border border-[#232630] bg-[#0b0c10] p-4" dir="ltr">
                <div className="flex items-center gap-2 text-xs font-semibold text-white">
                  <FolderGit2 className="size-4 text-sky-400" />
                  <span>NuLimitPy Project Architecture</span>
                </div>
                <div className="mt-3 grid grid-cols-1 gap-2.5 font-mono text-xs sm:grid-cols-2 lg:grid-cols-4">
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <FileCode2 className="size-4 text-sky-400 mb-1.5" />
                    <div className="font-semibold text-white">engine/nulimitpy_engine.py</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      Lexer, AST Parser, Static Analyzer, Parallel ThreadPool &amp; Span Profiler.
                    </p>
                  </div>
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <Cpu className="size-4 text-emerald-400 mb-1.5" />
                    <div className="font-semibold text-white">src/components/ui/agent-trace.tsx</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      60fps scrubbable trace waterfall, sub-ms ruler, retry chips &amp; playhead.
                    </p>
                  </div>
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <Terminal className="size-4 text-amber-400 mb-1.5" />
                    <div className="font-semibold text-white">native/NuLimitPyStudio.cs</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      100% Pure C# WPF Native Windows .EXE (Zero Browser, Direct Desktop Window &amp; CLR Engine).
                    </p>
                  </div>
                  <div className="rounded-lg border border-[#1e212b] bg-[#111319] p-3">
                    <PackageCheck className="size-4 text-purple-400 mb-1.5" />
                    <div className="font-semibold text-white">.vscode/tasks.json &amp; launch.json</div>
                    <p className="mt-1 text-[11px] text-[#7f8594]">
                      Preconfigured F5 Debug &amp; Ctrl+Shift+B single-file .EXE packaging tasks.
                    </p>
                  </div>
                </div>
              </div>
            </div>
          </motion.div>
        )}
      </main>
    </div>
  )
}
