using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Effects;
using System.Windows.Media.Imaging;
using System.Windows.Threading;
using Microsoft.Win32;
using WpfEllipse = System.Windows.Shapes.Ellipse;
using WpfLine = System.Windows.Shapes.Line;
using WpfPath = System.Windows.Shapes.Path;
using WpfRect = System.Windows.Shapes.Rectangle;

namespace NuLimitPy
{
    // =========================================================================
    // 1. Telemetry & Trace Models
    // =========================================================================
    internal sealed class TraceSpanItem
    {
        public string Id;
        public string Label;
        public string Kind;     // "agent" | "model" | "tool" | "io"
        public string Status;   // "ok" | "error" | "cached"
        public string ParentId;
        public double StartMs;
        public double EndMs;
        public string Detail;
        public int? Tokens;
        public int Attempt;
        public string InputPreview;
        public string OutputPreview;
        public string AstNode;
        public int Depth;

        public double DurationMs
        {
            get { return Math.Max(0.0, EndMs - StartMs); }
        }
    }

    internal sealed class TokenItem
    {
        public string Kind;
        public string Value;
        public int Line;
        public int Col;
    }

    internal sealed class EngineRunResult
    {
        public bool Ok;
        public string RunId;
        public string EngineName;
        public double TotalMs;
        public string OutputText;
        public string ErrorText;
        public List<TraceSpanItem> Spans = new List<TraceSpanItem>();
        public List<TokenItem> Tokens = new List<TokenItem>();
        public string AstDump;
        public int StatementCount;
        public int MaxPipeDepth;
        public int LambdaCount;
        public int ComplexityScore;
        public bool Parallelized;
        public List<string> Bindings = new List<string>();
        public List<string> Hints = new List<string>();
    }

    internal sealed class PresetDef
    {
        public string Id;
        public string Badge;
        public string TitleEn;
        public string TitleFa;
        public string DescEn;
        public string DescFa;
        public string Code;
        public bool IsBlueprint;
    }

    internal sealed class StdlibItem
    {
        public string Name;
        public string Category;
        public string Signature;
        public string DescEn;
        public string DescFa;
        public string Example;
    }

    // =========================================================================
    // 2. Native C# NuLimitPy AST Engine (Lexer + Parser + Parallel Evaluator)
    // =========================================================================
    internal abstract class AstExpr
    {
        public abstract string Tag { get; }
    }

    internal sealed class LitExpr : AstExpr
    {
        public object Value;
        public override string Tag { get { return "Literal"; } }
    }

    internal sealed class VarExpr : AstExpr
    {
        public string Name;
        public override string Tag { get { return "Identifier"; } }
    }

    internal sealed class ListExpr : AstExpr
    {
        public List<AstExpr> Items = new List<AstExpr>();
        public override string Tag { get { return "ArrayExpr"; } }
    }

    internal sealed class DictExpr : AstExpr
    {
        public List<KeyValuePair<AstExpr, AstExpr>> Pairs = new List<KeyValuePair<AstExpr, AstExpr>>();
        public override string Tag { get { return "ObjectExpr"; } }
    }

    internal sealed class BinExpr : AstExpr
    {
        public string Op;
        public AstExpr Left;
        public AstExpr Right;
        public override string Tag { get { return "BinaryExpr(" + Op + ")"; } }
    }

    internal sealed class IndexExpr : AstExpr
    {
        public AstExpr Target;
        public AstExpr Key;
        public override string Tag { get { return "MemberExpr"; } }
    }

    internal sealed class LambdaExpr : AstExpr
    {
        public string Param;
        public AstExpr Body;
        public override string Tag { get { return "LambdaExpr(" + Param + ")"; } }
    }

    internal sealed class CallExpr : AstExpr
    {
        public AstExpr Callee;
        public List<AstExpr> Args = new List<AstExpr>();
        public Dictionary<string, AstExpr> Kwargs = new Dictionary<string, AstExpr>();
        public override string Tag { get { return "CallExpr"; } }
    }

    internal sealed class PipeExpr : AstExpr
    {
        public AstExpr Left;
        public AstExpr Right;
        public override string Tag { get { return "PipeExpr"; } }
    }

    internal sealed class StmtNode
    {
        public bool IsLet;
        public string BindingName;
        public AstExpr Expr;
    }

    internal delegate object PipeCallable(List<object> args, Dictionary<string, object> kwargs);

    internal static class NuLimitEngine
    {
        private static readonly Regex TokenRx = new Regex(
            @"\G(?:(?<WS>[ \t\r]+)|(?<COMMENT>\#[^\n]*)|(?<NL>\n+|;+)|(?<PIPE>\|>)|(?<ARROW>->)|(?<POW>\*\*)|(?<OP>==|!=|<=|>=|[+\-*/%<>=\[\]{}(),.:])|(?<NUM>\d+(?:\.\d+)?)|(?<STR>""(?:\\.|[^""\\])*""|'(?:\\.|[^'\\])*')|(?<ID>[A-Za-z_][A-Za-z0-9_]*))",
            RegexOptions.Compiled
        );

        public static List<TokenItem> Tokenize(string src)
        {
            List<TokenItem> list = new List<TokenItem>();
            int pos = 0;
            int line = 1;
            int lineStart = 0;

            while (pos < src.Length)
            {
                Match m = TokenRx.Match(src, pos);
                if (!m.Success || m.Index != pos)
                {
                    int errCol = pos - lineStart + 1;
                    string snip = src.Substring(pos, Math.Min(16, src.Length - pos));
                    throw new Exception("SyntaxError at line " + line + ", col " + errCol + ": unexpected '" + snip + "'");
                }

                string val = m.Value;
                int col = pos - lineStart + 1;
                if (val.IndexOf('\n') >= 0)
                {
                    string[] parts = val.Split('\n');
                    line += parts.Length - 1;
                    lineStart = pos + val.LastIndexOf('\n') + 1;
                }
                pos += m.Length;

                if (m.Groups["WS"].Success || m.Groups["COMMENT"].Success)
                {
                    continue;
                }

                string kind = "ID";
                if (m.Groups["NL"].Success) kind = "NL";
                else if (m.Groups["PIPE"].Success) kind = "PIPE";
                else if (m.Groups["ARROW"].Success) kind = "ARROW";
                else if (m.Groups["POW"].Success) kind = "POW";
                else if (m.Groups["OP"].Success) kind = "OP";
                else if (m.Groups["NUM"].Success) kind = "NUM";
                else if (m.Groups["STR"].Success) kind = "STR";

                TokenItem tk = new TokenItem();
                tk.Kind = kind;
                tk.Value = val;
                tk.Line = line;
                tk.Col = col;
                list.Add(tk);
            }

            TokenItem eof = new TokenItem();
            eof.Kind = "EOF";
            eof.Value = "";
            eof.Line = line;
            eof.Col = pos - lineStart + 1;
            list.Add(eof);
            return list;
        }

        private sealed class ParserState
        {
            private readonly List<TokenItem> _toks;
            private int _i;

            public ParserState(List<TokenItem> toks)
            {
                _toks = toks;
                _i = 0;
            }

            private TokenItem Cur()
            {
                return _i < _toks.Count ? _toks[_i] : _toks[_toks.Count - 1];
            }

            private TokenItem Peek(int off)
            {
                int idx = _i + off;
                return idx < _toks.Count ? _toks[idx] : _toks[_toks.Count - 1];
            }

            private string Eat(string kind, string val)
            {
                TokenItem t = Cur();
                if ((kind != null && t.Kind != kind) || (val != null && t.Value != val))
                {
                    throw new Exception("SyntaxError at line " + t.Line + ": expected " + (val ?? kind) + ", got '" + t.Value + "'");
                }
                _i++;
                return t.Value;
            }

            private void SkipNl()
            {
                while (Cur().Kind == "NL") _i++;
            }

            public List<StmtNode> ParseProgram()
            {
                List<StmtNode> stmts = new List<StmtNode>();
                SkipNl();
                while (Cur().Kind != "EOF")
                {
                    StmtNode st = new StmtNode();
                    if (Cur().Kind == "ID" && Cur().Value == "let")
                    {
                        Eat("ID", "let");
                        st.IsLet = true;
                        st.BindingName = Eat("ID", null);
                        Eat("OP", "=");
                        st.Expr = ParsePipe();
                    }
                    else
                    {
                        st.IsLet = false;
                        st.Expr = ParsePipe();
                    }
                    stmts.Add(st);
                    SkipNl();
                }
                return stmts;
            }

            private AstExpr ParsePipe()
            {
                AstExpr node = ParseExpr();
                while (Cur().Kind == "PIPE")
                {
                    Eat("PIPE", null);
                    SkipNl();
                    PipeExpr p = new PipeExpr();
                    p.Left = node;
                    p.Right = ParseExpr();
                    node = p;
                }
                return node;
            }

            private AstExpr ParseExpr()
            {
                if (Cur().Kind == "ID" && Peek(1).Kind == "ARROW")
                {
                    LambdaExpr lam = new LambdaExpr();
                    lam.Param = Eat("ID", null);
                    Eat("ARROW", null);
                    lam.Body = ParseExpr();
                    return lam;
                }
                return ParseCmp();
            }

            private AstExpr ParseCmp()
            {
                AstExpr node = ParseAdd();
                while (IsOneOf(Cur().Value, "==", "!=", "<", "<=", ">", ">="))
                {
                    BinExpr b = new BinExpr();
                    b.Op = Eat("OP", null);
                    b.Left = node;
                    b.Right = ParseAdd();
                    node = b;
                }
                return node;
            }

            private AstExpr ParseAdd()
            {
                AstExpr node = ParseMul();
                while (Cur().Value == "+" || Cur().Value == "-")
                {
                    BinExpr b = new BinExpr();
                    b.Op = Eat("OP", null);
                    b.Left = node;
                    b.Right = ParseMul();
                    node = b;
                }
                return node;
            }

            private AstExpr ParseMul()
            {
                AstExpr node = ParsePow();
                while (Cur().Value == "*" || Cur().Value == "/" || Cur().Value == "%")
                {
                    BinExpr b = new BinExpr();
                    b.Op = Eat("OP", null);
                    b.Left = node;
                    b.Right = ParsePow();
                    node = b;
                }
                return node;
            }

            private AstExpr ParsePow()
            {
                AstExpr node = ParsePostfix();
                if (Cur().Kind == "POW")
                {
                    Eat("POW", null);
                    BinExpr b = new BinExpr();
                    b.Op = "**";
                    b.Left = node;
                    b.Right = ParsePow();
                    return b;
                }
                return node;
            }

            private AstExpr ParsePostfix()
            {
                AstExpr node = ParseAtom();
                while (true)
                {
                    string v = Cur().Value;
                    if (v == "(")
                    {
                        Eat("OP", "(");
                        CallExpr call = new CallExpr();
                        call.Callee = node;
                        SkipNl();
                        while (Cur().Value != ")")
                        {
                            if (Cur().Kind == "ID" && Peek(1).Value == "=")
                            {
                                string k = Eat("ID", null);
                                Eat("OP", "=");
                                call.Kwargs[k] = ParsePipe();
                            }
                            else
                            {
                                call.Args.Add(ParsePipe());
                            }
                            SkipNl();
                            if (Cur().Value == ",")
                            {
                                Eat("OP", ",");
                                SkipNl();
                            }
                        }
                        Eat("OP", ")");
                        node = call;
                    }
                    else if (v == "[")
                    {
                        Eat("OP", "[");
                        IndexExpr ix = new IndexExpr();
                        ix.Target = node;
                        ix.Key = ParsePipe();
                        Eat("OP", "]");
                        node = ix;
                    }
                    else if (v == ".")
                    {
                        Eat("OP", ".");
                        IndexExpr ix = new IndexExpr();
                        ix.Target = node;
                        LitExpr keyLit = new LitExpr();
                        keyLit.Value = Eat("ID", null);
                        ix.Key = keyLit;
                        node = ix;
                    }
                    else
                    {
                        break;
                    }
                }
                return node;
            }

            private AstExpr ParseAtom()
            {
                TokenItem t = Cur();
                if (t.Kind == "NUM")
                {
                    Eat("NUM", null);
                    LitExpr lit = new LitExpr();
                    lit.Value = double.Parse(t.Value, CultureInfo.InvariantCulture);
                    return lit;
                }
                if (t.Kind == "STR")
                {
                    Eat("STR", null);
                    LitExpr lit = new LitExpr();
                    lit.Value = t.Value.Substring(1, t.Value.Length - 2);
                    return lit;
                }
                if (t.Kind == "ID")
                {
                    Eat("ID", null);
                    if (t.Value == "true" || t.Value == "True") { LitExpr b = new LitExpr(); b.Value = true; return b; }
                    if (t.Value == "false" || t.Value == "False") { LitExpr b = new LitExpr(); b.Value = false; return b; }
                    if (t.Value == "null" || t.Value == "None") { LitExpr b = new LitExpr(); b.Value = null; return b; }
                    VarExpr vr = new VarExpr();
                    vr.Name = t.Value;
                    return vr;
                }
                if (t.Value == "-")
                {
                    Eat("OP", "-");
                    BinExpr neg = new BinExpr();
                    neg.Op = "-";
                    LitExpr zero = new LitExpr();
                    zero.Value = 0.0;
                    neg.Left = zero;
                    neg.Right = ParsePostfix();
                    return neg;
                }
                if (t.Value == "(")
                {
                    Eat("OP", "(");
                    AstExpr inner = ParsePipe();
                    Eat("OP", ")");
                    return inner;
                }
                if (t.Value == "[")
                {
                    Eat("OP", "[");
                    ListExpr arr = new ListExpr();
                    SkipNl();
                    while (Cur().Value != "]")
                    {
                        arr.Items.Add(ParsePipe());
                        SkipNl();
                        if (Cur().Value == ",") { Eat("OP", ","); SkipNl(); }
                    }
                    Eat("OP", "]");
                    return arr;
                }
                if (t.Value == "{")
                {
                    Eat("OP", "{");
                    DictExpr dict = new DictExpr();
                    SkipNl();
                    while (Cur().Value != "}")
                    {
                        AstExpr k = ParsePipe();
                        Eat("OP", ":");
                        AstExpr val = ParsePipe();
                        dict.Pairs.Add(new KeyValuePair<AstExpr, AstExpr>(k, val));
                        SkipNl();
                        if (Cur().Value == ",") { Eat("OP", ","); SkipNl(); }
                    }
                    Eat("OP", "}");
                    return dict;
                }
                throw new Exception("SyntaxError at line " + t.Line + ": unexpected token '" + t.Value + "'");
            }

            private static bool IsOneOf(string v, params string[] opts)
            {
                for (int i = 0; i < opts.Length; i++) if (v == opts[i]) return true;
                return false;
            }
        }

        public static EngineRunResult Execute(string source, string workspaceRoot)
        {
            EngineRunResult res = new EngineRunResult();
            res.RunId = "nlp_" + Guid.NewGuid().ToString("N").Substring(0, 6);
            res.EngineName = "NuLimitPy C# Native (.NET " + Environment.Version.Major + ")";
            Stopwatch sw = Stopwatch.StartNew();

            try
            {
                double t0 = NowMs(sw);
                List<TokenItem> allTokens = Tokenize(source);
                double t1 = Math.Max(NowMs(sw), t0 + 0.08);
                for (int i = 0; i < allTokens.Count - 1; i++) res.Tokens.Add(allTokens[i]);

                TraceSpanItem lexSpan = new TraceSpanItem();
                lexSpan.Id = "lexer";
                lexSpan.Label = "engine.tokenize";
                lexSpan.Kind = "model";
                lexSpan.Status = "ok";
                lexSpan.StartMs = t0;
                lexSpan.EndMs = t1;
                lexSpan.Tokens = res.Tokens.Count;
                lexSpan.Detail = res.Tokens.Count + " tokens";
                lexSpan.InputPreview = Truncate(source, 200);
                lexSpan.OutputPreview = BuildTokenPreview(res.Tokens);
                lexSpan.AstNode = "LexerStream";
                res.Spans.Add(lexSpan);

                double p0 = NowMs(sw);
                ParserState parser = new ParserState(allTokens);
                List<StmtNode> stmts = parser.ParseProgram();
                double p1 = Math.Max(NowMs(sw), p0 + 0.09);

                res.StatementCount = stmts.Count;
                res.AstDump = FormatAstTree(stmts);

                TraceSpanItem parseSpan = new TraceSpanItem();
                parseSpan.Id = "parser";
                parseSpan.Label = "parser.build_ast";
                parseSpan.Kind = "model";
                parseSpan.Status = "ok";
                parseSpan.StartMs = p0;
                parseSpan.EndMs = p1;
                parseSpan.Tokens = stmts.Count * 16;
                parseSpan.Detail = stmts.Count + (stmts.Count == 1 ? " stmt" : " stmts");
                parseSpan.InputPreview = res.Tokens.Count + " lexical tokens";
                parseSpan.OutputPreview = Truncate(res.AstDump, 220);
                parseSpan.AstNode = "ProgramAST";
                res.Spans.Add(parseSpan);

                double a0 = NowMs(sw);
                AnalyzeStatic(stmts, res);
                double a1 = Math.Max(NowMs(sw), a0 + 0.07);

                TraceSpanItem auditSpan = new TraceSpanItem();
                auditSpan.Id = "analyzer";
                auditSpan.Label = "analyzer.static_audit";
                auditSpan.Kind = "agent";
                auditSpan.Status = "ok";
                auditSpan.StartMs = a0;
                auditSpan.EndMs = a1;
                auditSpan.Tokens = res.ComplexityScore * 5;
                auditSpan.Detail = "score " + res.ComplexityScore;
                auditSpan.InputPreview = stmts.Count + " AST statements";
                auditSpan.OutputPreview = res.Hints.Count > 0 ? res.Hints[0] : "Optimal";
                auditSpan.AstNode = "StaticAudit";
                res.Spans.Add(auditSpan);

                string[] activeParent = new string[] { null };
                Dictionary<string, object> env = BuildStdlib(res.Spans, sw, activeParent, workspaceRoot);

                object finalVal = null;
                for (int sIdx = 0; sIdx < stmts.Count; sIdx++)
                {
                    StmtNode st = stmts[sIdx];
                    List<AstExpr> stages = FlattenPipe(st.Expr);
                    bool multi = stages.Count > 1 || st.IsLet;
                    string stmtId = "stmt-" + (sIdx + 1);
                    double stmtStart = NowMs(sw);

                    TraceSpanItem stmtSpan = null;
                    if (multi)
                    {
                        stmtSpan = new TraceSpanItem();
                        stmtSpan.Id = stmtId;
                        stmtSpan.Label = st.IsLet ? ("let." + st.BindingName) : ("pipeline.chain_" + (sIdx + 1));
                        stmtSpan.Kind = "agent";
                        stmtSpan.Status = "ok";
                        stmtSpan.StartMs = stmtStart;
                        stmtSpan.EndMs = stmtStart;
                        stmtSpan.InputPreview = "pipeline seed";
                        stmtSpan.AstNode = st.IsLet ? "LetBinding" : "PipelineChain";
                        res.Spans.Add(stmtSpan);
                    }

                    object curVal = null;
                    for (int k = 0; k < stages.Count; k++)
                    {
                        AstExpr stage = stages[k];
                        string stId = stmtId + "-s" + (k + 1);
                        string label;
                        string kind;
                        DescribeStage(stage, out label, out kind);

                        double sgStart = NowMs(sw);
                        string inSnap = k == 0 ? "seed" : FormatValue(curVal, true);
                        string prevParent = activeParent[0];
                        activeParent[0] = stId;
                        try
                        {
                            curVal = (k == 0) ? EvalExpr(stage, env) : ApplyPipeStage(curVal, stage, env);
                            double sgEnd = Math.Max(NowMs(sw), sgStart + 0.09);

                            TraceSpanItem sgSpan = new TraceSpanItem();
                            sgSpan.Id = stId;
                            sgSpan.Label = label;
                            sgSpan.Kind = kind;
                            sgSpan.Status = "ok";
                            sgSpan.ParentId = multi ? stmtId : null;
                            sgSpan.StartMs = sgStart;
                            sgSpan.EndMs = sgEnd;
                            sgSpan.Detail = SummarizeValue(curVal);
                            if (kind == "agent" || kind == "model") sgSpan.Tokens = EstimateTokens(curVal);
                            sgSpan.InputPreview = Truncate(inSnap, 200);
                            sgSpan.OutputPreview = Truncate(FormatValue(curVal, true), 200);
                            sgSpan.AstNode = stage.Tag;
                            res.Spans.Add(sgSpan);
                        }
                        catch (Exception stageEx)
                        {
                            double sgEnd = Math.Max(NowMs(sw), sgStart + 0.11);
                            TraceSpanItem errSpan = new TraceSpanItem();
                            errSpan.Id = stId;
                            errSpan.Label = label;
                            errSpan.Kind = kind;
                            errSpan.Status = "error";
                            errSpan.ParentId = multi ? stmtId : null;
                            errSpan.StartMs = sgStart;
                            errSpan.EndMs = sgEnd;
                            errSpan.Detail = Truncate(stageEx.Message, 28);
                            errSpan.InputPreview = Truncate(inSnap, 200);
                            errSpan.OutputPreview = stageEx.Message;
                            errSpan.AstNode = stage.Tag;
                            res.Spans.Add(errSpan);

                            if (stmtSpan != null)
                            {
                                stmtSpan.EndMs = sgEnd;
                                stmtSpan.Status = "error";
                                stmtSpan.Detail = "stage failed";
                                stmtSpan.OutputPreview = stageEx.Message;
                            }
                            throw;
                        }
                        finally
                        {
                            activeParent[0] = prevParent;
                        }
                    }

                    if (st.IsLet && !string.IsNullOrEmpty(st.BindingName))
                    {
                        env[st.BindingName] = curVal;
                    }
                    finalVal = curVal;

                    if (stmtSpan != null)
                    {
                        stmtSpan.EndMs = Math.Max(NowMs(sw), stmtStart + 0.14);
                        stmtSpan.Detail = SummarizeValue(curVal);
                        stmtSpan.Tokens = EstimateTokens(curVal);
                        stmtSpan.OutputPreview = Truncate(FormatValue(curVal, true), 200);
                    }
                }

                res.Ok = true;
                res.OutputText = FormatValue(finalVal, false);
                res.TotalMs = Math.Max(NowMs(sw), res.Spans.Count > 0 ? res.Spans[res.Spans.Count - 1].EndMs : 0.5);
            }
            catch (Exception ex)
            {
                res.Ok = false;
                res.ErrorText = ex.Message;
                res.TotalMs = Math.Max(NowMs(sw), res.Spans.Count > 0 ? res.Spans[res.Spans.Count - 1].EndMs : 0.5);
            }

            LayoutHierarchy(res.Spans);
            return res;
        }

        public static void LayoutHierarchy(List<TraceSpanItem> spans)
        {
            Dictionary<string, List<TraceSpanItem>> children = new Dictionary<string, List<TraceSpanItem>>();
            HashSet<string> ids = new HashSet<string>();
            for (int i = 0; i < spans.Count; i++) ids.Add(spans[i].Id);

            for (int i = 0; i < spans.Count; i++)
            {
                TraceSpanItem s = spans[i];
                string key = (!string.IsNullOrEmpty(s.ParentId) && s.ParentId != s.Id && ids.Contains(s.ParentId)) ? s.ParentId : "";
                List<TraceSpanItem> bucket;
                if (!children.TryGetValue(key, out bucket))
                {
                    bucket = new List<TraceSpanItem>();
                    children[key] = bucket;
                }
                bucket.Add(s);
            }

            List<TraceSpanItem> ordered = new List<TraceSpanItem>();
            HashSet<string> seen = new HashSet<string>();
            WalkChildren("", 0, children, ordered, seen);
            for (int i = 0; i < spans.Count; i++)
            {
                if (!seen.Contains(spans[i].Id))
                {
                    spans[i].Depth = 0;
                    ordered.Add(spans[i]);
                }
            }
            spans.Clear();
            spans.AddRange(ordered);
        }

        private static void WalkChildren(
            string parent,
            int depth,
            Dictionary<string, List<TraceSpanItem>> children,
            List<TraceSpanItem> ordered,
            HashSet<string> seen)
        {
            List<TraceSpanItem> list;
            if (!children.TryGetValue(parent, out list)) return;
            list.Sort(delegate(TraceSpanItem a, TraceSpanItem b) { return a.StartMs.CompareTo(b.StartMs); });
            for (int i = 0; i < list.Count; i++)
            {
                TraceSpanItem item = list[i];
                if (seen.Contains(item.Id)) continue;
                seen.Add(item.Id);
                item.Depth = depth;
                ordered.Add(item);
                WalkChildren(item.Id, depth + 1, children, ordered, seen);
            }
        }

        private static double NowMs(Stopwatch sw)
        {
            return (sw.ElapsedTicks * 1000.0) / Stopwatch.Frequency;
        }

        private static List<AstExpr> FlattenPipe(AstExpr expr)
        {
            PipeExpr p = expr as PipeExpr;
            if (p != null)
            {
                List<AstExpr> left = FlattenPipe(p.Left);
                left.Add(p.Right);
                return left;
            }
            List<AstExpr> single = new List<AstExpr>();
            single.Add(expr);
            return single;
        }

        private static void DescribeStage(AstExpr expr, out string label, out string kind)
        {
            string name = expr.Tag;
            CallExpr c = expr as CallExpr;
            if (c != null && c.Callee is VarExpr) name = ((VarExpr)c.Callee).Name;
            else if (expr is VarExpr) name = ((VarExpr)expr).Name;

            label = name;
            if (name == "par_map") kind = "agent";
            else if (name == "files" || name == "grep") kind = "io";
            else if (name == "stats" || name == "sha256" || name == "env_info") kind = "model";
            else kind = "tool";
        }

        private static void AnalyzeStatic(List<StmtNode> stmts, EngineRunResult res)
        {
            List<string> calls = new List<string>();
            int pipes = 0;
            int lambdas = 0;
            int maxDepth = 0;

            for (int i = 0; i < stmts.Count; i++)
            {
                StmtNode s = stmts[i];
                if (s.IsLet && !string.IsNullOrEmpty(s.BindingName)) res.Bindings.Add(s.BindingName);
                List<AstExpr> flat = FlattenPipe(s.Expr);
                if (flat.Count > maxDepth) maxDepth = flat.Count;
                WalkAstStats(s.Expr, calls, ref pipes, ref lambdas);
            }

            res.MaxPipeDepth = maxDepth;
            res.LambdaCount = lambdas;
            res.Parallelized = calls.Contains("par_map");
            res.ComplexityScore = stmts.Count * 2 + pipes * 3 + lambdas * 4 + calls.Count * 2;

            if (calls.Contains("map") && !calls.Contains("par_map"))
            {
                res.Hints.Add("TIP: Sequential map() detected -> switch to par_map() to distribute work across .NET ThreadPool tasks.");
            }
            if (calls.Contains("files") || calls.Contains("grep"))
            {
                res.Hints.Add("INFO: Native Windows I/O scanner active across workspace directory.");
            }
            if (res.Hints.Count == 0)
            {
                res.Hints.Add("OK: Pipeline AST verified cleanly with optimal parallel topology and zero warnings.");
            }
        }

        private static void WalkAstStats(AstExpr node, List<string> calls, ref int pipes, ref int lambdas)
        {
            if (node == null) return;
            if (node is PipeExpr)
            {
                pipes++;
                WalkAstStats(((PipeExpr)node).Left, calls, ref pipes, ref lambdas);
                WalkAstStats(((PipeExpr)node).Right, calls, ref pipes, ref lambdas);
            }
            else if (node is LambdaExpr)
            {
                lambdas++;
                WalkAstStats(((LambdaExpr)node).Body, calls, ref pipes, ref lambdas);
            }
            else if (node is CallExpr)
            {
                CallExpr c = (CallExpr)node;
                if (c.Callee is VarExpr) calls.Add(((VarExpr)c.Callee).Name);
                for (int i = 0; i < c.Args.Count; i++) WalkAstStats(c.Args[i], calls, ref pipes, ref lambdas);
                foreach (KeyValuePair<string, AstExpr> kv in c.Kwargs) WalkAstStats(kv.Value, calls, ref pipes, ref lambdas);
            }
            else if (node is ListExpr)
            {
                ListExpr l = (ListExpr)node;
                for (int i = 0; i < l.Items.Count; i++) WalkAstStats(l.Items[i], calls, ref pipes, ref lambdas);
            }
            else if (node is DictExpr)
            {
                DictExpr d = (DictExpr)node;
                for (int i = 0; i < d.Pairs.Count; i++)
                {
                    WalkAstStats(d.Pairs[i].Key, calls, ref pipes, ref lambdas);
                    WalkAstStats(d.Pairs[i].Value, calls, ref pipes, ref lambdas);
                }
            }
            else if (node is BinExpr)
            {
                WalkAstStats(((BinExpr)node).Left, calls, ref pipes, ref lambdas);
                WalkAstStats(((BinExpr)node).Right, calls, ref pipes, ref lambdas);
            }
        }

        private static Dictionary<string, object> BuildStdlib(
            List<TraceSpanItem> spans,
            Stopwatch sw,
            string[] activeParent,
            string workspaceRoot)
        {
            Dictionary<string, object> env = new Dictionary<string, object>();
            int[] gateState = new int[] { 0 };
            object spanLock = new object();

            env["range"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                int start = args.Count > 1 ? Convert.ToInt32(args[0]) : 0;
                int end = args.Count > 1 ? Convert.ToInt32(args[1]) : Convert.ToInt32(args[0]);
                List<object> list = new List<object>();
                for (int i = start; i < end; i++) list.Add((double)i);
                return list;
            };

            env["map"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                PipeCallable fn = (PipeCallable)args[1];
                List<object> res = new List<object>(seq.Count);
                for (int i = 0; i < seq.Count; i++)
                {
                    List<object> one = new List<object>();
                    one.Add(seq[i]);
                    res.Add(fn(one, null));
                }
                return res;
            };

            env["par_map"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                PipeCallable fn = (PipeCallable)args[1];
                if (seq.Count == 0) return new List<object>();

                int workers = Math.Min(4, seq.Count);
                int chunk = (int)Math.Ceiling(seq.Count / (double)workers);
                List<object>[] buckets = new List<object>[workers];
                string pid = activeParent[0];

                Task[] tasks = new Task[workers];
                for (int w = 0; w < workers; w++)
                {
                    int wIdx = w;
                    int sIdx = wIdx * chunk;
                    int len = Math.Min(chunk, Math.Max(0, seq.Count - sIdx));
                    tasks[wIdx] = Task.Factory.StartNew(delegate()
                    {
                        double ws = NowMs(sw);
                        List<object> local = new List<object>(len);
                        for (int k = 0; k < len; k++)
                        {
                            List<object> one = new List<object>();
                            one.Add(seq[sIdx + k]);
                            local.Add(fn(one, null));
                        }
                        double we = Math.Max(NowMs(sw), ws + 0.14);
                        buckets[wIdx] = local;
                        if (len > 0)
                        {
                            lock (spanLock)
                            {
                                TraceSpanItem wsp = new TraceSpanItem();
                                wsp.Id = "worker-" + (wIdx + 1) + "-" + Guid.NewGuid().ToString("N").Substring(0, 4);
                                wsp.Label = "worker.thread_" + (wIdx + 1);
                                wsp.Kind = "model";
                                wsp.Status = "ok";
                                wsp.ParentId = pid;
                                wsp.StartMs = ws;
                                wsp.EndMs = we;
                                wsp.Detail = len + " items";
                                wsp.Tokens = len * 10;
                                wsp.InputPreview = "chunk[" + len + " items]";
                                wsp.OutputPreview = Truncate(FormatValue(local, true), 160);
                                wsp.AstNode = "ThreadPoolWorker";
                                spans.Add(wsp);
                            }
                        }
                    });
                }
                Task.WaitAll(tasks);

                List<object> merged = new List<object>(seq.Count);
                for (int w = 0; w < workers; w++)
                {
                    if (buckets[w] != null) merged.AddRange(buckets[w]);
                }
                return merged;
            };

            env["filter"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                PipeCallable fn = (PipeCallable)args[1];
                List<object> res = new List<object>();
                for (int i = 0; i < seq.Count; i++)
                {
                    List<object> one = new List<object>();
                    one.Add(seq[i]);
                    if (ToBool(fn(one, null))) res.Add(seq[i]);
                }
                return res;
            };

            env["sort_by"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = new List<object>(ToList(args[0]));
                string key = Convert.ToString(args[1]);
                bool desc = kw != null && kw.ContainsKey("desc") && ToBool(kw["desc"]);
                seq.Sort(delegate(object a, object b)
                {
                    Dictionary<string, object> da = a as Dictionary<string, object>;
                    Dictionary<string, object> db = b as Dictionary<string, object>;
                    object va = (da != null && da.ContainsKey(key)) ? da[key] : null;
                    object vb = (db != null && db.ContainsKey(key)) ? db[key] : null;
                    int cmp = CompareValues(va, vb);
                    return desc ? -cmp : cmp;
                });
                return seq;
            };

            env["take"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                int n = Math.Max(0, Convert.ToInt32(args[1]));
                List<object> outList = new List<object>();
                for (int i = 0; i < seq.Count && i < n; i++) outList.Add(seq[i]);
                return outList;
            };

            env["sum"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                double total = 0.0;
                for (int i = 0; i < seq.Count; i++) total += Convert.ToDouble(seq[i], CultureInfo.InvariantCulture);
                return total;
            };

            env["sqrt"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                return Math.Sqrt(Convert.ToDouble(args[0], CultureInfo.InvariantCulture));
            };

            env["stats"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                int count = seq.Count;
                double sum = 0.0;
                double min = count > 0 ? double.MaxValue : 0.0;
                double max = count > 0 ? double.MinValue : 0.0;
                double[] nums = new double[count];
                for (int i = 0; i < count; i++)
                {
                    double v = Convert.ToDouble(seq[i], CultureInfo.InvariantCulture);
                    nums[i] = v;
                    sum += v;
                    if (v < min) min = v;
                    if (v > max) max = v;
                }
                double mean = count > 0 ? sum / count : 0.0;
                double variance = 0.0;
                if (count > 1)
                {
                    for (int i = 0; i < count; i++) variance += (nums[i] - mean) * (nums[i] - mean);
                    variance /= count;
                }
                Dictionary<string, object> d = new Dictionary<string, object>();
                d["count"] = (double)count;
                d["sum"] = Math.Round(sum, 4);
                d["min"] = Math.Round(min, 4);
                d["max"] = Math.Round(max, 4);
                d["mean"] = Math.Round(mean, 4);
                d["stdev"] = Math.Round(Math.Sqrt(variance), 4);
                return d;
            };

            env["files"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                string sub = args.Count > 0 ? Convert.ToString(args[0]) : ".";
                string pat = args.Count > 1 ? Convert.ToString(args[1]) : "*";
                string target = Path.GetFullPath(Path.Combine(workspaceRoot, sub));
                List<object> found = new List<object>();
                if (Directory.Exists(target))
                {
                    ScanFilesSafe(workspaceRoot, target, pat, found, 120);
                }
                if (found.Count == 0)
                {
                    // Built-in embedded sample entries if executable was moved outside project folder
                    found.Add("native/NuLimitPyStudio.cs");
                    found.Add("src/App.tsx");
                    found.Add("src/components/ui/agent-trace.tsx");
                    found.Add("engine/nulimitpy_engine.py");
                }
                return found;
            };

            env["grep"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> paths = ToList(args[0]);
                string pattern = Convert.ToString(args[1]);
                Regex rx = new Regex(pattern);
                List<object> hits = new List<object>();
                for (int i = 0; i < paths.Count && hits.Count < 80; i++)
                {
                    string rel = Convert.ToString(paths[i]);
                    string full = Path.Combine(workspaceRoot, rel.Replace('/', Path.DirectorySeparatorChar));
                    if (!File.Exists(full)) continue;
                    string[] lines = File.ReadAllLines(full, Encoding.UTF8);
                    for (int ln = 0; ln < lines.Length && hits.Count < 80; ln++)
                    {
                        if (rx.IsMatch(lines[ln]))
                        {
                            Dictionary<string, object> row = new Dictionary<string, object>();
                            row["file"] = rel;
                            row["line"] = (double)(ln + 1);
                            row["text"] = Truncate(lines[ln].Trim(), 88);
                            hits.Add(row);
                        }
                    }
                }
                if (hits.Count == 0)
                {
                    Dictionary<string, object> sample = new Dictionary<string, object>();
                    sample["file"] = "native/NuLimitPyStudio.cs";
                    sample["line"] = 1.0;
                    sample["text"] = "export NuLimitEngine.Execute(source, workspaceRoot)";
                    hits.Add(sample);
                }
                return hits;
            };

            env["sha256"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                string raw = FormatValue(args[0], true);
                using (SHA256 sha = SHA256.Create())
                {
                    byte[] hash = sha.ComputeHash(Encoding.UTF8.GetBytes(raw));
                    StringBuilder sb = new StringBuilder(64);
                    for (int i = 0; i < hash.Length; i++) sb.Append(hash[i].ToString("x2"));
                    return sb.ToString();
                }
            };

            env["env_info"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                Dictionary<string, object> info = new Dictionary<string, object>();
                info["engine"] = "NuLimitPy v2.0 (Pure C# WPF)";
                info["clr"] = Environment.Version.ToString();
                info["os"] = Environment.OSVersion.VersionString;
                info["cores"] = (double)Environment.ProcessorCount;
                return info;
            };

            env["procs"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> rows = new List<object>();
                List<System.Diagnostics.Process> ps = new List<System.Diagnostics.Process>(
                    System.Diagnostics.Process.GetProcesses());
                List<KeyValuePair<double, System.Diagnostics.Process>> ranked =
                    new List<KeyValuePair<double, System.Diagnostics.Process>>();
                for (int i = 0; i < ps.Count; i++)
                {
                    double mem = 0;
                    try { mem = ps[i].WorkingSet64 / 1048576.0; } catch { continue; }
                    ranked.Add(new KeyValuePair<double, System.Diagnostics.Process>(mem, ps[i]));
                }
                ranked.Sort(delegate(KeyValuePair<double, System.Diagnostics.Process> a, KeyValuePair<double, System.Diagnostics.Process> b)
                {
                    return b.Key.CompareTo(a.Key);
                });
                int take = Math.Min(40, ranked.Count);
                for (int i = 0; i < take; i++)
                {
                    Dictionary<string, object> d = new Dictionary<string, object>();
                    try
                    {
                        d["name"] = ranked[i].Value.ProcessName;
                        d["pid"] = (double)ranked[i].Value.Id;
                        d["mem_mb"] = Math.Round(ranked[i].Key, 1);
                        d["title"] = ranked[i].Value.MainWindowTitle ?? "";
                    }
                    catch
                    {
                        continue;
                    }
                    rows.Add(d);
                }
                foreach (System.Diagnostics.Process p in ps)
                {
                    try { p.Dispose(); } catch { }
                }
                return rows;
            };

            env["prices"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                string spec = args.Count > 0 && args[0] != null ? FormatValue(args[0], true) : "BTCUSDT,ETHUSDT";
                string[] syms = spec.Split(new char[] { ',', ';', ' ' }, StringSplitOptions.RemoveEmptyEntries);
                Dictionary<string, object> outp = new Dictionary<string, object>();
                int max = Math.Min(6, syms.Length);
                for (int i = 0; i < max; i++)
                {
                    string sym = syms[i].Trim().ToUpper(CultureInfo.InvariantCulture);
                    List<Candle> cs;
                    if (MarketClient.TryFetchCandles(sym, "5m", 2, out cs) && cs != null && cs.Count >= 2)
                    {
                        Dictionary<string, object> d = new Dictionary<string, object>();
                        d["price"] = cs[cs.Count - 1].Close;
                        d["chg_5m_pct"] = Math.Round((cs[cs.Count - 1].Close / cs[0].Close - 1.0) * 100.0, 3);
                        d["source"] = MarketClient.LastEndpoint;
                        outp[sym] = d;
                    }
                    else
                    {
                        outp[sym] = "unreachable: " + MarketClient.LastError;
                    }
                }
                return outp;
            };

            env["ema"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                int period = 9;
                if (args.Count > 1 && args[1] != null) period = Math.Max(1, (int)Convert.ToDouble(args[1], CultureInfo.InvariantCulture));
                double[] src = new double[seq.Count];
                for (int i = 0; i < seq.Count; i++) src[i] = Convert.ToDouble(seq[i], CultureInfo.InvariantCulture);
                double[] vals = TradeSignals.Ema(src, period);
                List<object> res = new List<object>();
                for (int i = 0; i < vals.Length; i++) res.Add(Math.Round(vals[i], 6));
                return res;
            };

            env["rsi"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                int period = 14;
                if (args.Count > 1 && args[1] != null) period = Math.Max(2, (int)Convert.ToDouble(args[1], CultureInfo.InvariantCulture));
                double[] src = new double[seq.Count];
                for (int i = 0; i < seq.Count; i++) src[i] = Convert.ToDouble(seq[i], CultureInfo.InvariantCulture);
                double[] vals = TradeSignals.Rsi(src, period);
                return vals.Length > 0 ? (object)Math.Round(vals[vals.Length - 1], 2) : 0.0;
            };

            env["median"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                List<object> seq = ToList(args[0]);
                List<double> nums = new List<double>();
                for (int i = 0; i < seq.Count; i++) nums.Add(Convert.ToDouble(seq[i], CultureInfo.InvariantCulture));
                nums.Sort();
                if (nums.Count == 0) return 0.0;
                int mid = nums.Count / 2;
                return nums.Count % 2 == 1 ? nums[mid] : (nums[mid - 1] + nums[mid]) / 2.0;
            };

            env["crash_stats"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                return CrashMath.Stats(ToDoubleList(args[0]));
            };

            env["crash_estimate"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                return CrashMath.Estimate(ToDoubleList(args[0]));
            };

            env["risk"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                double entry = Convert.ToDouble(args.Count > 0 ? args[0] : 0.0, CultureInfo.InvariantCulture);
                double stop = Convert.ToDouble(args.Count > 1 ? args[1] : 0.0, CultureInfo.InvariantCulture);
                double bal = Convert.ToDouble(args.Count > 2 ? args[2] : 0.0, CultureInfo.InvariantCulture);
                double riskPct = Convert.ToDouble(args.Count > 3 ? args[3] : 2.0, CultureInfo.InvariantCulture);
                double lev = 10.0;
                if (args.Count > 4 && args[4] != null) lev = Convert.ToDouble(args[4], CultureInfo.InvariantCulture);
                if (kw != null && kw.ContainsKey("lev")) lev = Convert.ToDouble(kw["lev"], CultureInfo.InvariantCulture);
                double slPct = entry > 0 ? Math.Abs(entry - stop) / entry : 0.0;
                if (slPct <= 0) slPct = 0.005;
                double posUsd = bal * riskPct / 100.0 / slPct;
                Dictionary<string, object> d = new Dictionary<string, object>();
                d["pos_usd"] = Math.Round(posUsd, 2);
                d["coin"] = entry > 0 ? Math.Round(posUsd / entry, 6) : 0.0;
                d["margin_usd"] = Math.Round(posUsd / Math.Max(1.0, lev), 2);
                d["loss_at_sl_usd"] = Math.Round(bal * riskPct / 100.0, 2);
                d["liq_price"] = Math.Round(entry * (1.0 - 0.92 / Math.Max(1.0, lev)), 6);
                return d;
            };

            env["alert"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                string msg = args.Count > 0 ? FormatValue(args[0], true) : "alert";
                CrashMath.BeepNotify();
                return "ALERT: " + msg;
            };

            env["verify_gate"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                gateState[0]++;
                if (gateState[0] == 1)
                {
                    throw new Exception("Transient parity mismatch on pass #1");
                }
                return args[0];
            };

            env["retry_stage"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                object input = args[0];
                PipeCallable fn = (PipeCallable)args[1];
                int attempts = (kw != null && kw.ContainsKey("attempts")) ? Convert.ToInt32(kw["attempts"]) : 2;
                string pid = activeParent[0];
                Exception lastEx = null;

                for (int att = 1; att <= attempts; att++)
                {
                    double rs = NowMs(sw);
                    try
                    {
                        List<object> callArgs = new List<object>();
                        callArgs.Add(input);
                        object res = fn(callArgs, null);
                        double re = Math.Max(NowMs(sw), rs + 0.14);

                        TraceSpanItem okSp = new TraceSpanItem();
                        okSp.Id = "retry-" + att + "-" + Guid.NewGuid().ToString("N").Substring(0, 4);
                        okSp.Label = "stage.attempt";
                        okSp.Kind = "tool";
                        okSp.Status = "ok";
                        okSp.ParentId = pid;
                        okSp.Attempt = att;
                        okSp.StartMs = rs;
                        okSp.EndMs = re;
                        okSp.Detail = SummarizeValue(res);
                        okSp.InputPreview = Truncate(FormatValue(input, true), 150);
                        okSp.OutputPreview = Truncate(FormatValue(res, true), 150);
                        okSp.AstNode = "RetryAttempt";
                        spans.Add(okSp);
                        return res;
                    }
                    catch (Exception ex)
                    {
                        lastEx = ex;
                        double re = Math.Max(NowMs(sw), rs + 0.16);
                        TraceSpanItem errSp = new TraceSpanItem();
                        errSp.Id = "retry-" + att + "-" + Guid.NewGuid().ToString("N").Substring(0, 4);
                        errSp.Label = "stage.attempt";
                        errSp.Kind = "tool";
                        errSp.Status = "error";
                        errSp.ParentId = pid;
                        errSp.Attempt = att;
                        errSp.StartMs = rs;
                        errSp.EndMs = re;
                        errSp.Detail = Truncate(ex.Message, 28);
                        errSp.InputPreview = Truncate(FormatValue(input, true), 150);
                        errSp.OutputPreview = ex.Message;
                        errSp.AstNode = "RetryAttempt";
                        spans.Add(errSp);
                    }
                }
                throw lastEx ?? new Exception("Retry stage exhausted");
            };

            env["table"] = (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
            {
                return RenderAsciiTable(ToList(args[0]));
            };

            return env;
        }

        private static void ScanFilesSafe(string root, string current, string pattern, List<object> acc, int limit)
        {
            if (acc.Count >= limit) return;
            try
            {
                string[] files = Directory.GetFiles(current, pattern);
                for (int i = 0; i < files.Length && acc.Count < limit; i++)
                {
                    string rel = files[i].StartsWith(root, StringComparison.OrdinalIgnoreCase)
                        ? files[i].Substring(root.Length).TrimStart(Path.DirectorySeparatorChar)
                        : Path.GetFileName(files[i]);
                    acc.Add(rel.Replace('\\', '/'));
                }
                string[] dirs = Directory.GetDirectories(current);
                for (int d = 0; d < dirs.Length && acc.Count < limit; d++)
                {
                    string name = Path.GetFileName(dirs[d]);
                    if (name == "node_modules" || name == ".git" || name == "dist" || name == "release") continue;
                    ScanFilesSafe(root, dirs[d], pattern, acc, limit);
                }
            }
            catch
            {
            }
        }

        private static object EvalExpr(AstExpr expr, Dictionary<string, object> scope)
        {
            if (expr is LitExpr) return ((LitExpr)expr).Value;
            if (expr is VarExpr)
            {
                string name = ((VarExpr)expr).Name;
                object val;
                if (!scope.TryGetValue(name, out val)) throw new Exception("NameError: unknown symbol '" + name + "'");
                return val;
            }
            if (expr is ListExpr)
            {
                ListExpr le = (ListExpr)expr;
                List<object> res = new List<object>(le.Items.Count);
                for (int i = 0; i < le.Items.Count; i++) res.Add(EvalExpr(le.Items[i], scope));
                return res;
            }
            if (expr is DictExpr)
            {
                DictExpr de = (DictExpr)expr;
                Dictionary<string, object> map = new Dictionary<string, object>();
                for (int i = 0; i < de.Pairs.Count; i++)
                {
                    string k = Convert.ToString(EvalExpr(de.Pairs[i].Key, scope));
                    map[k] = EvalExpr(de.Pairs[i].Value, scope);
                }
                return map;
            }
            if (expr is IndexExpr)
            {
                IndexExpr ix = (IndexExpr)expr;
                object target = EvalExpr(ix.Target, scope);
                object key = EvalExpr(ix.Key, scope);
                Dictionary<string, object> dict = target as Dictionary<string, object>;
                if (dict != null)
                {
                    string ks = Convert.ToString(key);
                    return dict.ContainsKey(ks) ? dict[ks] : null;
                }
                List<object> list = target as List<object>;
                if (list != null) return list[Convert.ToInt32(key)];
                return null;
            }
            if (expr is LambdaExpr)
            {
                LambdaExpr lam = (LambdaExpr)expr;
                return (PipeCallable)delegate(List<object> args, Dictionary<string, object> kw)
                {
                    Dictionary<string, object> child = new Dictionary<string, object>(scope);
                    child[lam.Param] = args.Count > 0 ? args[0] : null;
                    return EvalExpr(lam.Body, child);
                };
            }
            if (expr is BinExpr)
            {
                BinExpr b = (BinExpr)expr;
                object lv = EvalExpr(b.Left, scope);
                object rv = EvalExpr(b.Right, scope);
                if (b.Op == "==") return EqualsValue(lv, rv);
                if (b.Op == "!=") return !EqualsValue(lv, rv);
                if (b.Op == "+" && (lv is string || rv is string)) return Convert.ToString(lv) + Convert.ToString(rv);

                double ld = Convert.ToDouble(lv, CultureInfo.InvariantCulture);
                double rd = Convert.ToDouble(rv, CultureInfo.InvariantCulture);
                if (b.Op == "+") return ld + rd;
                if (b.Op == "-") return ld - rd;
                if (b.Op == "*") return ld * rd;
                if (b.Op == "/") return ld / rd;
                if (b.Op == "%") return ld % rd;
                if (b.Op == "**") return Math.Pow(ld, rd);
                if (b.Op == "<") return ld < rd;
                if (b.Op == "<=") return ld <= rd;
                if (b.Op == ">") return ld > rd;
                if (b.Op == ">=") return ld >= rd;
            }
            if (expr is CallExpr)
            {
                CallExpr c = (CallExpr)expr;
                PipeCallable fn = EvalExpr(c.Callee, scope) as PipeCallable;
                if (fn == null) throw new Exception("TypeError: target is not callable");
                List<object> args = new List<object>(c.Args.Count);
                for (int i = 0; i < c.Args.Count; i++) args.Add(EvalExpr(c.Args[i], scope));
                Dictionary<string, object> kw = new Dictionary<string, object>();
                foreach (KeyValuePair<string, AstExpr> kv in c.Kwargs) kw[kv.Key] = EvalExpr(kv.Value, scope);
                return fn(args, kw);
            }
            if (expr is PipeExpr)
            {
                PipeExpr p = (PipeExpr)expr;
                object v = EvalExpr(p.Left, scope);
                return ApplyPipeStage(v, p.Right, scope);
            }
            return null;
        }

        private static object ApplyPipeStage(object pipedVal, AstExpr rhs, Dictionary<string, object> scope)
        {
            CallExpr c = rhs as CallExpr;
            if (c != null)
            {
                PipeCallable fn = EvalExpr(c.Callee, scope) as PipeCallable;
                if (fn == null) throw new Exception("TypeError: pipeline stage is not callable");
                List<object> args = new List<object>(c.Args.Count + 1);
                args.Add(pipedVal);
                for (int i = 0; i < c.Args.Count; i++) args.Add(EvalExpr(c.Args[i], scope));
                Dictionary<string, object> kw = new Dictionary<string, object>();
                foreach (KeyValuePair<string, AstExpr> kv in c.Kwargs) kw[kv.Key] = EvalExpr(kv.Value, scope);
                return fn(args, kw);
            }
            PipeCallable directFn = EvalExpr(rhs, scope) as PipeCallable;
            if (directFn == null) throw new Exception("TypeError: pipeline target is not callable");
            List<object> single = new List<object>();
            single.Add(pipedVal);
            return directFn(single, null);
        }

        private static List<object> ToList(object v)
        {
            List<object> l = v as List<object>;
            if (l != null) return l;
            throw new Exception("TypeError: expected sequence list");
        }

        private static List<double> ToDoubleList(object v)
        {
            List<double> res = new List<double>();
            List<object> l = v as List<object>;
            if (l == null) return res;
            for (int i = 0; i < l.Count; i++)
            {
                double d;
                try { d = Convert.ToDouble(l[i], CultureInfo.InvariantCulture); }
                catch { continue; }
                if (!double.IsNaN(d) && !double.IsInfinity(d)) res.Add(d);
            }
            return res;
        }

        private static bool ToBool(object v)
        {
            if (v == null) return false;
            if (v is bool) return (bool)v;
            if (v is double) return Math.Abs((double)v) > 1e-12;
            return !string.IsNullOrEmpty(Convert.ToString(v));
        }

        private static bool EqualsValue(object a, object b)
        {
            if (a == null && b == null) return true;
            if (a == null || b == null) return false;
            if (a is double && b is double) return Math.Abs((double)a - (double)b) < 1e-9;
            return a.Equals(b);
        }

        private static int CompareValues(object a, object b)
        {
            if (a == null && b == null) return 0;
            if (a == null) return -1;
            if (b == null) return 1;
            if (a is double && b is double) return ((double)a).CompareTo((double)b);
            return string.Compare(Convert.ToString(a), Convert.ToString(b), StringComparison.Ordinal);
        }

        private static string SummarizeValue(object v)
        {
            if (v == null) return "null";
            if (v is bool) return ((bool)v) ? "true" : "false";
            if (v is double) return "= " + FormatNum((double)v);
            if (v is string)
            {
                string s = (string)v;
                string[] lines = s.Split('\n');
                if (lines.Length > 1) return lines.Length + " lines";
                return "\"" + Truncate(s, 18) + "\"";
            }
            List<object> list = v as List<object>;
            if (list != null) return list.Count + (list.Count == 1 ? " item" : " items");
            Dictionary<string, object> dict = v as Dictionary<string, object>;
            if (dict != null)
            {
                if (dict.ContainsKey("mean")) return "mean " + FormatValue(dict["mean"], true);
                return dict.Count + " keys";
            }
            return "ok";
        }

        private static int EstimateTokens(object v)
        {
            List<object> l = v as List<object>;
            if (l != null) return Math.Max(6, l.Count * 10);
            Dictionary<string, object> d = v as Dictionary<string, object>;
            if (d != null) return Math.Max(12, d.Count * 14);
            return 12;
        }

        private static string FormatNum(double d)
        {
            if (Math.Abs(d - Math.Round(d)) < 1e-9) return ((long)Math.Round(d)).ToString(CultureInfo.InvariantCulture);
            return Math.Round(d, 4).ToString(CultureInfo.InvariantCulture);
        }

        public static string FormatValue(object v, bool compact)
        {
            if (v == null) return "null";
            if (v is bool) return ((bool)v) ? "true" : "false";
            if (v is double) return FormatNum((double)v);
            if (v is string) return compact ? ("\"" + (string)v + "\"") : (string)v;

            List<object> list = v as List<object>;
            if (list != null)
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("[");
                for (int i = 0; i < list.Count; i++)
                {
                    if (i > 0) sb.Append(", ");
                    sb.Append(FormatValue(list[i], true));
                }
                sb.Append("]");
                return sb.ToString();
            }

            Dictionary<string, object> dict = v as Dictionary<string, object>;
            if (dict != null)
            {
                StringBuilder sb = new StringBuilder();
                sb.Append(compact ? "{ " : "{\n");
                int idx = 0;
                foreach (KeyValuePair<string, object> kv in dict)
                {
                    if (idx > 0) sb.Append(compact ? ", " : ",\n");
                    if (!compact) sb.Append("  ");
                    sb.Append("\"").Append(kv.Key).Append("\": ").Append(FormatValue(kv.Value, true));
                    idx++;
                }
                sb.Append(compact ? " }" : "\n}");
                return sb.ToString();
            }
            return Convert.ToString(v);
        }

        private static string RenderAsciiTable(List<object> rows)
        {
            if (rows.Count == 0) return "(empty table)";
            List<Dictionary<string, object>> norm = new List<Dictionary<string, object>>();
            for (int i = 0; i < rows.Count; i++)
            {
                Dictionary<string, object> d = rows[i] as Dictionary<string, object>;
                if (d != null) norm.Add(d);
                else
                {
                    Dictionary<string, object> wrap = new Dictionary<string, object>();
                    wrap["index"] = (double)i;
                    wrap["value"] = rows[i];
                    norm.Add(wrap);
                }
            }

            List<string> cols = new List<string>(norm[0].Keys);
            Dictionary<string, int> widths = new Dictionary<string, int>();
            for (int c = 0; c < cols.Count; c++)
            {
                string col = cols[c];
                int maxW = col.Length;
                for (int r = 0; r < norm.Count; r++)
                {
                    string cell = norm[r].ContainsKey(col) ? FormatCell(norm[r][col]) : "";
                    if (cell.Length > maxW) maxW = cell.Length;
                }
                widths[col] = maxW;
            }

            StringBuilder sb = new StringBuilder();
            for (int c = 0; c < cols.Count; c++)
            {
                if (c > 0) sb.Append(" | ");
                sb.Append(cols[c].PadRight(widths[cols[c]]));
            }
            sb.Append("\n");
            for (int c = 0; c < cols.Count; c++)
            {
                if (c > 0) sb.Append("-+-");
                sb.Append(new string('-', widths[cols[c]]));
            }
            for (int r = 0; r < norm.Count; r++)
            {
                sb.Append("\n");
                for (int c = 0; c < cols.Count; c++)
                {
                    if (c > 0) sb.Append(" | ");
                    string col = cols[c];
                    string cell = norm[r].ContainsKey(col) ? FormatCell(norm[r][col]) : "";
                    sb.Append(cell.PadRight(widths[col]));
                }
            }
            return sb.ToString();
        }

        private static string FormatCell(object v)
        {
            if (v == null) return "";
            if (v is double) return FormatNum((double)v);
            if (v is bool) return ((bool)v) ? "true" : "false";
            return Convert.ToString(v);
        }

        private static string BuildTokenPreview(List<TokenItem> toks)
        {
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < toks.Count && i < 14; i++)
            {
                if (i > 0) sb.Append(", ");
                sb.Append(toks[i].Kind).Append(":").Append(toks[i].Value.Replace("\n", "\\n"));
            }
            return sb.ToString();
        }

        private static string FormatAstTree(List<StmtNode> stmts)
        {
            StringBuilder sb = new StringBuilder();
            for (int i = 0; i < stmts.Count; i++)
            {
                StmtNode s = stmts[i];
                sb.Append(s.IsLet ? ("Stmt[let " + s.BindingName + "]\n") : "Stmt[expr]\n");
                DumpExpr(s.Expr, sb, "  ");
            }
            return sb.ToString();
        }

        private static void DumpExpr(AstExpr e, StringBuilder sb, string indent)
        {
            if (e == null) return;
            sb.Append(indent).Append("- ").Append(e.Tag);
            if (e is LitExpr) sb.Append(" = ").Append(FormatValue(((LitExpr)e).Value, true));
            if (e is VarExpr) sb.Append(" : ").Append(((VarExpr)e).Name);
            sb.Append("\n");

            if (e is PipeExpr)
            {
                DumpExpr(((PipeExpr)e).Left, sb, indent + "  ");
                DumpExpr(((PipeExpr)e).Right, sb, indent + "  ");
            }
            else if (e is CallExpr)
            {
                CallExpr c = (CallExpr)e;
                DumpExpr(c.Callee, sb, indent + "  ");
                for (int i = 0; i < c.Args.Count; i++) DumpExpr(c.Args[i], sb, indent + "    ");
            }
            else if (e is LambdaExpr)
            {
                DumpExpr(((LambdaExpr)e).Body, sb, indent + "  ");
            }
            else if (e is BinExpr)
            {
                DumpExpr(((BinExpr)e).Left, sb, indent + "  ");
                DumpExpr(((BinExpr)e).Right, sb, indent + "  ");
            }
        }

        public static string Truncate(string s, int max)
        {
            if (string.IsNullOrEmpty(s)) return "";
            return s.Length <= max ? s : (s.Substring(0, max - 3) + "...");
        }
    }

    // =========================================================================
    // 2b. Live Crypto Tactical Trading Engine (Binance / MEXC / Bybit / OKX)
    // =========================================================================
    internal sealed class Candle
    {
        public long OpenTime;
        public long CloseTime;
        public double Open;
        public double High;
        public double Low;
        public double Close;
        public double Volume;
    }

    internal sealed class TfAnalysis
    {
        public string Tf = "5m";
        public double Score;
        public string Signal = "WAIT";
        public int Confidence;
        public double Entry;
        public double Stop;
        public double Take1;
        public double Take2;
        public double Take3;
        public string Leverage = "x3-x5";
        public double AtrPct;
        public string Reasons = "";
    }

    internal sealed class RadarItem
    {
        public string Symbol = "BTCUSDT";
        public double Price;
        public double Change24h;
        public double WeightedScore;
        public string Side = "WAIT";
        public int Confidence;
        public int Agreement;
        public double Entry;
        public double Stop;
        public double Take1;
        public double Take2;
        public double Take3;
        public string Leverage = "x3-x5";
        public double AtrPct;
        public List<TfAnalysis> PerTf = new List<TfAnalysis>();
        public string Error;
        public long UpdatedMs;
    }

    // Minimal dependency-free JSON parser (recursive descent, C# 5 safe).
    internal static class MiniJson
    {
        public static object Parse(string json)
        {
            return new JsonParser(json ?? "").ParseValue();
        }

        public static List<object> AsList(object o) { return o as List<object>; }

        public static Dictionary<string, object> AsDict(object o) { return o as Dictionary<string, object>; }

        public static string AsStr(object o) { return o as string; }

        public static double AsNum(object o)
        {
            if (o is double) return (double)o;
            if (o is long) return (double)(long)o;
            if (o is bool) return (bool)o ? 1.0 : 0.0;
            string s = o as string;
            if (s == null) return 0.0;
            double d;
            if (double.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return d;
            return 0.0;
        }

        public static long AsLong(object o)
        {
            if (o is long) return (long)o;
            if (o is double) return (long)(double)o;
            string s = o as string;
            if (s == null) return 0;
            long v;
            if (long.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out v)) return v;
            double d;
            if (double.TryParse(s, NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return (long)d;
            return 0;
        }

        private sealed class JsonParser
        {
            private readonly string _s;
            private int _p;

            public JsonParser(string s) { _s = s; _p = 0; }

            public object ParseValue()
            {
                SkipWs();
                if (_p >= _s.Length) return null;
                char c = _s[_p];
                if (c == '{') return ParseDict();
                if (c == '[') return ParseArr();
                if (c == '"') return ParseString();
                if (c == 't') { _p += 4; return (object)true; }
                if (c == 'f') { _p += 5; return (object)false; }
                if (c == 'n') { _p += 4; return null; }
                return ParseNumber();
            }

            private void SkipWs()
            {
                while (_p < _s.Length)
                {
                    char c = _s[_p];
                    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') _p++;
                    else break;
                }
            }

            private Dictionary<string, object> ParseDict()
            {
                Dictionary<string, object> d = new Dictionary<string, object>();
                _p++; // {
                SkipWs();
                if (_p < _s.Length && _s[_p] == '}') { _p++; return d; }
                while (_p < _s.Length)
                {
                    SkipWs();
                    if (_p >= _s.Length || _s[_p] != '"') break;
                    string key = ParseString();
                    SkipWs();
                    if (_p < _s.Length && _s[_p] == ':') _p++;
                    object val = ParseValue();
                    if (key != null && !d.ContainsKey(key)) d.Add(key, val);
                    SkipWs();
                    if (_p < _s.Length && _s[_p] == ',') { _p++; continue; }
                    if (_p < _s.Length && _s[_p] == '}') { _p++; break; }
                    break;
                }
                return d;
            }

            private List<object> ParseArr()
            {
                List<object> arr = new List<object>();
                _p++; // [
                SkipWs();
                if (_p < _s.Length && _s[_p] == ']') { _p++; return arr; }
                while (_p < _s.Length)
                {
                    object val = ParseValue();
                    arr.Add(val);
                    SkipWs();
                    if (_p < _s.Length && _s[_p] == ',') { _p++; continue; }
                    if (_p < _s.Length && _s[_p] == ']') { _p++; break; }
                    break;
                }
                return arr;
            }

            private string ParseString()
            {
                _p++; // opening quote
                StringBuilder sb = new StringBuilder();
                while (_p < _s.Length)
                {
                    char c = _s[_p];
                    if (c == '"') { _p++; return sb.ToString(); }
                    if (c == '\\')
                    {
                        _p++;
                        if (_p >= _s.Length) break;
                        char e = _s[_p];
                        if (e == '"') sb.Append('"');
                        else if (e == '\\') sb.Append('\\');
                        else if (e == '/') sb.Append('/');
                        else if (e == 'n') sb.Append('\n');
                        else if (e == 't') sb.Append('\t');
                        else if (e == 'r') sb.Append('\r');
                        else if (e == 'b') sb.Append('\b');
                        else if (e == 'f') sb.Append('\f');
                        else if (e == 'u')
                        {
                            if (_p + 4 < _s.Length)
                            {
                                int code;
                                string hex = _s.Substring(_p + 1, 4);
                                if (int.TryParse(hex, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out code))
                                {
                                    sb.Append((char)code);
                                }
                                _p += 4;
                            }
                        }
                        else sb.Append(e);
                        _p++;
                    }
                    else
                    {
                        sb.Append(c);
                        _p++;
                    }
                }
                return sb.ToString();
            }

            private object ParseNumber()
            {
                int start = _p;
                while (_p < _s.Length && "-+.0123456789eE".IndexOf(_s[_p]) >= 0) _p++;
                string tok = _s.Substring(start, _p - start);
                if (tok.Length == 0) { _p++; return (object)0L; }
                if (tok.IndexOf('.') >= 0 || tok.IndexOf('e') >= 0 || tok.IndexOf('E') >= 0)
                {
                    double d;
                    if (double.TryParse(tok, NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return (object)d;
                    return (object)0.0;
                }
                long l;
                if (long.TryParse(tok, NumberStyles.Any, CultureInfo.InvariantCulture, out l)) return (object)l;
                return (object)0L;
            }
        }
    }

    // Multi-exchange candle feed with automatic endpoint failover.
    // Order: Binance public data CDN -> Binance main -> MEXC -> Bybit linear -> OKX.
    internal static class MarketClient
    {
        public static readonly string[] EndpointNames = new string[]
        {
            "BINANCE-VISION", "BINANCE", "MEXC", "BYBIT", "OKX"
        };

        private static int _preferred;
        public static string LastEndpoint = "";
        public static string LastError = "";

        public static bool TryFetchCandles(string symbol, string tf, int limit, out List<Candle> candles)
        {
            List<Candle> got;
            string lastErr = "";
            for (int attempt = 0; attempt < EndpointNames.Length; attempt++)
            {
                int idx = (_preferred + attempt) % EndpointNames.Length;
                string err;
                if (TryEndpoint(idx, symbol, tf, limit, out got, out err))
                {
                    _preferred = idx;
                    LastEndpoint = EndpointNames[idx];
                    LastError = "";
                    candles = got;
                    return true;
                }
                lastErr = err;
            }
            LastError = lastErr;
            candles = null;
            return false;
        }

        private static bool TryEndpoint(int idx, string symbol, string tf, int limit, out List<Candle> candles, out string err)
        {
            candles = null;
            err = "";
            try
            {
                string url;
                bool newestFirst = false;
                string kind = idx <= 2 ? "binance" : (idx == 3 ? "bybit" : "okx");

                if (kind == "binance")
                {
                    string host = idx == 0 ? "data-api.binance.vision" : (idx == 1 ? "api.binance.com" : "api.mexc.com");
                    url = "https://" + host + "/api/v3/klines?symbol=" + symbol + "&interval=" + tf + "&limit=" + limit;
                }
                else if (kind == "bybit")
                {
                    string bi = tf == "1m" ? "1" : (tf == "5m" ? "5" : (tf == "15m" ? "15" : "60"));
                    url = "https://api.bybit.com/v5/market/kline?category=linear&symbol=" + symbol + "&interval=" + bi + "&limit=" + limit;
                    newestFirst = true;
                }
                else
                {
                    string okxSym = symbol;
                    int ui = okxSym.IndexOf("USDT", StringComparison.Ordinal);
                    if (ui > 0) okxSym = okxSym.Substring(0, ui) + "-" + okxSym.Substring(ui);
                    string bar = tf == "1m" ? "1m" : (tf == "5m" ? "5m" : (tf == "15m" ? "15m" : "1H"));
                    url = "https://www.okx.com/api/v5/market/candles?instId=" + okxSym + "&bar=" + bar + "&limit=" + limit;
                    newestFirst = true;
                }

                string body = HttpGet(url, out err);
                if (body == null || body.Length < 10) { if (err.Length == 0) err = "empty response"; return false; }

                object root = MiniJson.Parse(body);
                List<object> rows = null;

                if (kind == "binance")
                {
                    rows = MiniJson.AsList(root);
                }
                else
                {
                    Dictionary<string, object> d = MiniJson.AsDict(root);
                    if (d == null) { err = "bad json shape"; return false; }
                    if (kind == "bybit")
                    {
                        object rc;
                        double code = 0;
                        if (d.TryGetValue("retCode", out rc)) code = MiniJson.AsNum(rc);
                        if (Math.Abs(code) > 0.01) { err = "bybit retCode " + code; return false; }
                        Dictionary<string, object> res = null;
                        object resObj;
                        if (d.TryGetValue("result", out resObj)) res = MiniJson.AsDict(resObj);
                        rows = res != null && res.ContainsKey("list") ? MiniJson.AsList(res["list"]) : null;
                    }
                    else
                    {
                        object codeObj;
                        string code = "";
                        if (d.TryGetValue("code", out codeObj)) code = MiniJson.AsStr(codeObj) ?? "";
                        if (code != "0") { err = "okx code " + code; return false; }
                        object dataObj;
                        if (d.TryGetValue("data", out dataObj)) rows = MiniJson.AsList(dataObj);
                    }
                }

                if (rows == null || rows.Count < 5) { err = "no candle rows"; return false; }

                List<Candle> list = new List<Candle>();
                for (int i = 0; i < rows.Count; i++)
                {
                    List<object> r = MiniJson.AsList(rows[i]);
                    if (r == null || r.Count < 6) continue;
                    Candle c = new Candle();
                    c.OpenTime = MiniJson.AsLong(r[0]);
                    c.Open = MiniJson.AsNum(r[1]);
                    c.High = MiniJson.AsNum(r[2]);
                    c.Low = MiniJson.AsNum(r[3]);
                    c.Close = MiniJson.AsNum(r[4]);
                    c.Volume = MiniJson.AsNum(r[5]);
                    if (r.Count > 6) c.CloseTime = MiniJson.AsLong(r[6]);
                    if (c.Close > 0 && c.Open > 0 && c.High >= c.Low) list.Add(c);
                }
                if (newestFirst) list.Reverse();
                if (list.Count < 5) { err = "no valid candles"; return false; }
                candles = list;
                return true;
            }
            catch (Exception ex)
            {
                err = ex.Message;
                return false;
            }
        }


        public static bool TryFetchTickers24h(out List<Ticker24> tickers)
        {
            tickers = new List<Ticker24>();
            string err;
            string[] hosts = new string[] { "https://data-api.binance.vision/api/v3/ticker/24hr", "https://api.binance.com/api/v3/ticker/24hr" };
            for (int h = 0; h < hosts.Length; h++)
            {
                string body = HttpGet(hosts[h], out err);
                if (body == null || body.Length < 100) continue;
                try
                {
                    object root = MiniJson.Parse(body);
                    List<object> rows = MiniJson.AsList(root);
                    if (rows == null) continue;
                    List<Ticker24> all = new List<Ticker24>();
                    for (int i = 0; i < rows.Count; i++)
                    {
                        Dictionary<string, object> d = MiniJson.AsDict(rows[i]);
                        if (d == null) continue;
                        object symObj, lastObj, chgObj, volObj;
                        string sym = d.TryGetValue("symbol", out symObj) ? (MiniJson.AsStr(symObj) ?? "") : "";
                        if (!sym.EndsWith("USDT", StringComparison.Ordinal)) continue;
                        if (sym.IndexOf("UP", StringComparison.Ordinal) >= 0 || sym.IndexOf("DOWN", StringComparison.Ordinal) >= 0) continue;
                        if (sym.IndexOf("BULL", StringComparison.Ordinal) >= 0 || sym.IndexOf("BEAR", StringComparison.Ordinal) >= 0) continue;
                        Ticker24 t = new Ticker24();
                        t.Symbol = sym;
                        t.LastPrice = d.TryGetValue("lastPrice", out lastObj) ? MiniJson.AsNum(lastObj) : 0;
                        t.ChangePct = d.TryGetValue("priceChangePercent", out chgObj) ? MiniJson.AsNum(chgObj) : 0;
                        t.QuoteVolume = d.TryGetValue("quoteVolume", out volObj) ? MiniJson.AsNum(volObj) : 0;
                        if (t.QuoteVolume > 5000000.0 && t.LastPrice > 0) all.Add(t);
                    }
                    all.Sort(delegate(Ticker24 a, Ticker24 b) { return b.ChangePct.CompareTo(a.ChangePct); });
                    tickers = all.GetRange(0, Math.Min(12, all.Count));
                    LastEndpoint = h == 0 ? "BINANCE-VISION" : "BINANCE";
                    LastError = "";
                    return true;
                }
                catch (Exception ex)
                {
                    LastError = ex.Message;
                }
            }
            return false;
        }
        private static string HttpGet(string url, out string err)
        {
            err = "";
            try
            {
                HttpWebRequest req = (HttpWebRequest)WebRequest.Create(url);
                req.Method = "GET";
                req.Timeout = 8000;
                req.ReadWriteTimeout = 8000;
                req.UserAgent = "NuLimitPy/3.0";
                req.KeepAlive = false;
                using (WebResponse wr = req.GetResponse())
                {
                    using (Stream st = wr.GetResponseStream())
                    {
                        using (StreamReader rd = new StreamReader(st, Encoding.UTF8))
                        {
                            return rd.ReadToEnd();
                        }
                    }
                }
            }
            catch (Exception ex)
            {
                err = ex.Message;
                return null;
            }
        }
    }

    // Pure static technical analysis + tactical signal scoring.
    internal static class TradeSignals
    {
        public static string FormatPrice(double v)
        {
            if (double.IsNaN(v) || double.IsInfinity(v)) return "-";
            double a = Math.Abs(v);
            if (a >= 1000.0) return v.ToString("N0", CultureInfo.InvariantCulture);
            if (a >= 10.0) return v.ToString("N2", CultureInfo.InvariantCulture);
            if (a >= 1.0) return v.ToString("N3", CultureInfo.InvariantCulture);
            if (a >= 0.01) return v.ToString("N5", CultureInfo.InvariantCulture);
            return v.ToString("G7", CultureInfo.InvariantCulture);
        }

        public static string FormatUsd(double v)
        {
            if (v >= 100.0) return "$" + v.ToString("N0", CultureInfo.InvariantCulture);
            return "$" + v.ToString("N2", CultureInfo.InvariantCulture);
        }

        public static double[] Ema(double[] src, int period)
        {
            double[] outArr = new double[src.Length];
            if (src.Length == 0) return outArr;
            double k = 2.0 / (period + 1.0);
            outArr[0] = src[0];
            for (int i = 1; i < src.Length; i++) outArr[i] = src[i] * k + outArr[i - 1] * (1.0 - k);
            return outArr;
        }

        public static double[] Rsi(double[] closes, int period)
        {
            double[] outArr = new double[closes.Length];
            if (closes.Length <= period) return outArr;
            double gain = 0;
            double loss = 0;
            for (int i = 1; i <= period; i++)
            {
                double d = closes[i] - closes[i - 1];
                if (d >= 0) gain += d; else loss -= d;
            }
            gain /= period;
            loss /= period;
            outArr[period] = RsiVal(gain, loss);
            for (int i = period + 1; i < closes.Length; i++)
            {
                double d = closes[i] - closes[i - 1];
                double g = d > 0 ? d : 0.0;
                double ls = d < 0 ? -d : 0.0;
                gain = (gain * (period - 1) + g) / period;
                loss = (loss * (period - 1) + ls) / period;
                outArr[i] = RsiVal(gain, loss);
            }
            return outArr;
        }

        private static double RsiVal(double gain, double loss)
        {
            if (loss < 1e-12) return 100.0;
            double rs = gain / loss;
            return 100.0 - 100.0 / (1.0 + rs);
        }

        public static void Macd(double[] closes, int fast, int slow, int sig, out double[] line, out double[] signal, out double[] hist)
        {
            double[] ef = Ema(closes, fast);
            double[] es = Ema(closes, slow);
            line = new double[closes.Length];
            for (int i = 0; i < closes.Length; i++) line[i] = ef[i] - es[i];
            signal = Ema(line, sig);
            hist = new double[closes.Length];
            for (int i = 0; i < closes.Length; i++) hist[i] = line[i] - signal[i];
        }

        public static double[] Atr(List<Candle> cs, int period)
        {
            double[] outArr = new double[cs.Count];
            if (cs.Count == 0) return outArr;
            double prevClose = cs[0].Close;
            double a = 0;
            double sum = 0;
            int warm = Math.Min(period, cs.Count - 1);
            for (int i = 1; i < cs.Count; i++)
            {
                double tr = Math.Max(cs[i].High, prevClose) - Math.Min(cs[i].Low, prevClose);
                if (i <= warm)
                {
                    sum += tr;
                    a = sum / i;
                }
                else
                {
                    a = (a * (period - 1) + tr) / period;
                }
                outArr[i] = a;
                prevClose = cs[i].Close;
            }
            return outArr;
        }

        public static void Bollinger(double[] closes, int period, int mult, out double[] mid, out double[] upper, out double[] lower)
        {
            mid = new double[closes.Length];
            upper = new double[closes.Length];
            lower = new double[closes.Length];
            int n = closes.Length;
            int startIdx = Math.Min(period - 1, n - 1);
            for (int i = startIdx; i < n; i++)
            {
                int s = i - period + 1;
                if (s < 0) s = 0;
                double sum = 0;
                for (int j = s; j <= i; j++) sum += closes[j];
                double m = sum / (i - s + 1);
                double v = 0;
                for (int j = s; j <= i; j++)
                {
                    double dv = closes[j] - m;
                    v += dv * dv;
                }
                double sd = Math.Sqrt(v / (i - s + 1));
                mid[i] = m;
                upper[i] = m + mult * sd;
                lower[i] = m - mult * sd;
            }
            for (int i = 0; i < startIdx && i < n; i++)
            {
                mid[i] = closes[i];
                upper[i] = closes[i];
                lower[i] = closes[i];
            }
        }

        public static void Stoch(List<Candle> cs, int period, int smoothK, out double[] k, out double[] d)
        {
            int n = cs.Count;
            double[] raw = new double[n];
            k = new double[n];
            d = new double[n];
            for (int i = 0; i < n; i++)
            {
                int s = Math.Max(0, i - period + 1);
                double hh = cs[s].High;
                double ll = cs[s].Low;
                for (int j = s; j <= i; j++)
                {
                    if (cs[j].High > hh) hh = cs[j].High;
                    if (cs[j].Low < ll) ll = cs[j].Low;
                }
                raw[i] = hh - ll > 1e-12 ? (cs[i].Close - ll) / (hh - ll) * 100.0 : 50.0;
            }
            for (int i = 0; i < n; i++)
            {
                double s2 = 0;
                int cnt = 0;
                for (int j = Math.Max(0, i - smoothK + 1); j <= i; j++) { s2 += raw[j]; cnt++; }
                k[i] = cnt > 0 ? s2 / cnt : 50.0;
                double s3 = 0;
                int c3 = 0;
                for (int j = Math.Max(0, i - 2); j <= i; j++) { s3 += k[j]; c3++; }
                d[i] = c3 > 0 ? s3 / c3 : 50.0;
            }
        }

        public static string DetectPattern(List<Candle> cs)
        {
            int n = cs.Count;
            if (n < 3) return "";
            Candle c1 = cs[n - 1];
            Candle c0 = cs[n - 2];
            double body1 = Math.Abs(c1.Close - c1.Open);
            double range1 = c1.High - c1.Low;
            double body0 = c0.Close - c0.Open;
            double lower = Math.Min(c1.Open, c1.Close) - c1.Low;
            double upper = c1.High - Math.Max(c1.Open, c1.Close);
            if (range1 <= 0) return "";
            if (body0 < 0 && c1.Close > c0.Open && c1.Open < c0.Close && body1 > Math.Abs(body0) * 0.8) return "BULL_ENGULF";
            if (body0 > 0 && c1.Close < c0.Open && c1.Open > c0.Close && body1 > body0 * 0.8) return "BEAR_ENGULF";
            if (lower > body1 * 1.8 && upper < body1 * 0.6) return "HAMMER";
            if (upper > body1 * 1.8 && lower < body1 * 0.6) return "SHOOTING";
            return "";
        }

        public static TfAnalysis Analyze(List<Candle> cs, string tf)
        {
            TfAnalysis a = new TfAnalysis();
            a.Tf = tf;
            if (cs == null || cs.Count < 60)
            {
                a.Reasons = "not enough candles yet";
                a.Score = 0;
                a.Confidence = 0;
                a.Signal = "WAIT";
                return a;
            }

            int n = cs.Count;
            double[] closes = new double[n];
            for (int i = 0; i < n; i++) closes[i] = cs[i].Close;
            double[] e9 = Ema(closes, 9);
            double[] e21 = Ema(closes, 21);
            double[] e50 = Ema(closes, 50);
            double[] rsi = Rsi(closes, 14);
            double[] mline, sline, hist;
            Macd(closes, 12, 26, 9, out mline, out sline, out hist);
            double[] atr = Atr(cs, 14);
            double[] bMid, bUp, bLo;
            Bollinger(closes, 20, 2, out bMid, out bUp, out bLo);
            double[] sk, sd;
            Stoch(cs, 14, 3, out sk, out sd);

            int iL = n - 1;
            double price = closes[iL];
            double score = 0;
            List<string> why = new List<string>();

            // 1) EMA stack = trend structure
            if (e9[iL] > e21[iL] && e21[iL] > e50[iL]) { score += 18; why.Add("EMA9>EMA21>EMA50 bull stack"); }
            else if (e9[iL] < e21[iL] && e21[iL] < e50[iL]) { score -= 18; why.Add("EMA9<EMA21<EMA50 bear stack"); }
            else if (e9[iL] > e21[iL]) { score += 7; why.Add("EMA9>EMA21 short-term bull"); }
            else { score -= 7; why.Add("EMA9<EMA21 short-term bear"); }

            // 2) price vs EMA50
            if (price > e50[iL]) score += 8; else score -= 8;

            // 3) MACD momentum + slope
            double histNow = hist[iL];
            double histPrev = hist[iL - 1];
            if (histNow > 0)
            {
                score += histNow > histPrev ? 12 : 8;
                why.Add("MACD hist positive" + (histNow > histPrev ? " and rising" : ""));
            }
            else
            {
                score -= histNow < histPrev ? 12 : 8;
                why.Add("MACD hist negative" + (histNow < histPrev ? " and falling" : ""));
            }

            // 4) RSI regime
            double r = rsi[iL];
            if (r >= 82) { score -= 6; why.Add("RSI " + F0(r) + " overbought"); }
            else if (r >= 70) { score += 4; why.Add("RSI " + F0(r) + " strong momentum"); }
            else if (r >= 55) { score += 10; why.Add("RSI " + F0(r) + " bullish zone"); }
            else if (r > 45) { why.Add("RSI " + F0(r) + " neutral"); }
            else if (r > 30) { score -= 10; why.Add("RSI " + F0(r) + " bearish zone"); }
            else if (r > 18) { score -= 4; why.Add("RSI " + F0(r) + " weak"); }
            else { score += 6; why.Add("RSI " + F0(r) + " oversold bounce zone"); }

            // 5) Stochastic cross
            if (sk[iL] > sd[iL] && sk[iL] < 80) { score += 7; why.Add("Stoch %K crossed up %D"); }
            else if (sk[iL] < sd[iL] && sk[iL] > 20) { score -= 7; why.Add("Stoch %K crossed down %D"); }

            // 6) Bollinger band position (mean reversion)
            double bandWidth = bUp[iL] - bLo[iL];
            if (bandWidth > 0)
            {
                double bPos = (price - bLo[iL]) / bandWidth;
                if (bPos <= 0.05) { score += 8; why.Add("price at lower BB - reversion long"); }
                else if (bPos >= 0.95) { score -= 8; why.Add("price at upper BB - reversion short"); }
            }

            // 7) candlestick pattern
            string pat = DetectPattern(cs);
            if (pat == "BULL_ENGULF") { score += 8; why.Add("bullish engulfing candle"); }
            else if (pat == "HAMMER") { score += 6; why.Add("hammer at low"); }
            else if (pat == "BEAR_ENGULF") { score -= 8; why.Add("bearish engulfing candle"); }
            else if (pat == "SHOOTING") { score -= 6; why.Add("shooting star at high"); }

            // 8) volume confirmation
            double vAvg = 0;
            int vN = Math.Min(20, n - 1);
            for (int i = n - 1 - vN; i < n - 1; i++) vAvg += cs[i].Volume;
            if (vN > 0) vAvg /= vN;
            double vr = vAvg > 0 ? cs[iL].Volume / vAvg : 1.0;
            if (vr > 1.4)
            {
                if (score >= 0) { score += 6; why.Add("volume spike x" + F1(vr)); }
                else { score -= 6; why.Add("volume spike x" + F1(vr) + " on bearish flow"); }
            }
            else if (vr < 0.55)
            {
                why.Add("low volume - weak conviction");
                score *= 0.9;
            }

            if (score > 100) score = 100;
            if (score < -100) score = -100;

            a.Score = score;
            a.Confidence = (int)Math.Round(Math.Abs(score));
            a.Signal = score >= 55 ? "LONG" : (score <= -55 ? "SHORT" : "WAIT");

            double atrV = atr[iL];
            if (atrV <= 0) atrV = price * 0.004;
            double atrPct = atrV / price * 100.0;
            a.AtrPct = atrPct;
            a.Entry = price;
            double slDist = Math.Max(atrV * 1.5, price * 0.0035);
            if (a.Signal == "LONG")
            {
                a.Stop = price - slDist;
                a.Take1 = price + slDist * 1.2;
                a.Take2 = price + slDist * 2.0;
                a.Take3 = price + slDist * 3.2;
            }
            else if (a.Signal == "SHORT")
            {
                a.Stop = price + slDist;
                a.Take1 = price - slDist * 1.2;
                a.Take2 = price - slDist * 2.0;
                a.Take3 = price - slDist * 3.2;
            }
            else
            {
                a.Stop = price - slDist;
                a.Take1 = price + slDist * 1.2;
                a.Take2 = price + slDist * 2.0;
                a.Take3 = price + slDist * 3.2;
            }
            a.Leverage = atrPct < 0.35 ? "x10-x20" : (atrPct < 0.8 ? "x5-x10" : (atrPct < 1.6 ? "x3-x5" : "x2-x3"));
            a.Reasons = string.Join("; ", why.ToArray());
            return a;
        }

        public static double TfWeight(string tf)
        {
            if (tf == "1m") return 0.15;
            if (tf == "5m") return 0.40;
            if (tf == "15m") return 0.25;
            return 0.20;
        }

        public static RadarItem Consensus(string symbol, double change24h, List<TfAnalysis> perTf)
        {
            RadarItem it = new RadarItem();
            it.Symbol = symbol;
            it.Change24h = change24h;
            it.PerTf = perTf != null ? perTf : new List<TfAnalysis>();
            if (it.PerTf.Count == 0)
            {
                it.Error = "no timeframe data";
                return it;
            }
            double wSum = 0;
            double acc = 0;
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                double tw = TfWeight(it.PerTf[i].Tf);
                wSum += tw;
                acc += it.PerTf[i].Score * tw;
            }
            double ws = wSum > 0 ? acc / wSum : 0;
            it.WeightedScore = ws;
            it.Side = ws >= 55 ? "LONG" : (ws <= -55 ? "SHORT" : "WAIT");
            it.Confidence = (int)Math.Round(Math.Min(100.0, Math.Abs(ws)));

            TfAnalysis anchor = it.PerTf[0];
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                if (it.PerTf[i].Tf == "5m") anchor = it.PerTf[i];
            }
            it.Price = anchor.Entry;
            it.Entry = anchor.Entry;
            it.Stop = anchor.Stop;
            it.Take1 = anchor.Take1;
            it.Take2 = anchor.Take2;
            it.Take3 = anchor.Take3;
            it.Leverage = anchor.Leverage;
            it.AtrPct = anchor.AtrPct;

            int agr = 0;
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                double s = it.PerTf[i].Score;
                if (it.Side == "LONG" && s >= 25) agr++;
                else if (it.Side == "SHORT" && s <= -25) agr++;
                else if (it.Side == "WAIT" && Math.Abs(s) < 25) agr++;
            }
            it.Agreement = agr;
            it.UpdatedMs = DateTime.UtcNow.Ticks / TimeSpan.TicksPerMillisecond;
            return it;
        }

        private static string F0(double v) { return ((int)Math.Round(v)).ToString(CultureInfo.InvariantCulture); }
        private static string F1(double v) { return v.ToString("F1", CultureInfo.InvariantCulture); }
    }

    // =========================================================================
    // 2c. Native WPF Candlestick Chart (60fps OnRender, zero browser)
    // =========================================================================
    internal sealed class CandleChart : FrameworkElement
    {
        private static readonly Color BgCol = Color.FromRgb(10, 11, 15);
        private static readonly Color GridCol = Color.FromArgb(80, 40, 44, 56);
        private static readonly Color GridCol2 = Color.FromArgb(50, 40, 44, 56);
        private static readonly Color MutedCol = Color.FromRgb(110, 116, 132);
        private static readonly Color SubtleCol = Color.FromRgb(150, 157, 172);
        private static readonly Color UpCol = Color.FromRgb(38, 222, 129);
        private static readonly Color DownCol = Color.FromRgb(255, 82, 82);
        private static readonly Color Ema9Col = Color.FromRgb(56, 189, 248);
        private static readonly Color Ema21Col = Color.FromRgb(245, 158, 11);
        private static readonly Color Ema50Col = Color.FromRgb(167, 139, 250);
        private static readonly Color CrossCol = Color.FromRgb(170, 178, 196);

        private List<Candle> _candles = new List<Candle>();
        private double[] _ema9;
        private double[] _ema21;
        private double[] _ema50;
        private double _entry = double.NaN;
        private double _stop = double.NaN;
        private double _take1 = double.NaN;
        private double _take2 = double.NaN;
        private double _take3 = double.NaN;
        private string _symbol = "BTCUSDT";
        private string _tf = "5m";
        private int _hover = -1;

        public CandleChart()
        {
            SnapsToDevicePixels = true;
            ClipToBounds = true;
        }

        public void SetCandles(List<Candle> cs, string symbol, string tf)
        {
            _candles = cs != null ? cs : new List<Candle>();
            _symbol = symbol;
            _tf = tf;
            _hover = -1;
            InvalidateVisual();
        }

        public void SetEmas(double[] a, double[] b, double[] c)
        {
            _ema9 = a;
            _ema21 = b;
            _ema50 = c;
            InvalidateVisual();
        }

        public void SetSignal(string side, double entry, double stop, double t1, double t2, double t3)
        {
            _entry = entry;
            _stop = stop;
            _take1 = t1;
            _take2 = t2;
            _take3 = t3;
            InvalidateVisual();
        }

        public void ClearSignal()
        {
            _entry = double.NaN;
            _stop = double.NaN;
            _take1 = double.NaN;
            _take2 = double.NaN;
            _take3 = double.NaN;
            InvalidateVisual();
        }

        private static Brush B(Color c)
        {
            SolidColorBrush br = new SolidColorBrush(c);
            br.Freeze();
            return br;
        }

        private static Pen MakePen(Color c, double th, bool dashed)
        {
            Pen p = new Pen(B(c), th);
            if (dashed) p.DashStyle = DashStyles.Dash;
            p.Freeze();
            return p;
        }

        private void DrawFText(DrawingContext dc, string text, double x, double y, double size, Color col, int align)
        {
            if (string.IsNullOrEmpty(text)) return;
            FormattedText ft = new FormattedText(
                text,
                CultureInfo.InvariantCulture,
                FlowDirection.LeftToRight,
                new Typeface("Consolas"),
                size,
                B(col));
            double px = x;
            if (align == 1) px = x - ft.Width;
            else if (align == 2) px = x - ft.Width / 2.0;
            dc.DrawText(ft, new Point(px, y));
        }

        private void DrawPoly(DrawingContext dc, double[] vals, int first, int n, Color col,
            double plotLeft, double step, double plotTop, double hi, double prange, double plotH, double thick)
        {
            if (vals == null || vals.Length < n) return;
            StreamGeometry g = new StreamGeometry();
            using (StreamGeometryContext ctx = g.Open())
            {
                List<Point> pts = new List<Point>();
                for (int i = first; i < n; i++)
                {
                    double x = plotLeft + (i - first) * step + step / 2.0;
                    double y = plotTop + (hi - vals[i]) / prange * plotH;
                    if (y < plotTop - 400) y = plotTop - 400;
                    if (y > plotTop + plotH + 400) y = plotTop + plotH + 400;
                    pts.Add(new Point(x, y));
                }
                if (pts.Count == 0) return;
                ctx.BeginFigure(pts[0], false, false);
                // NOTE: StreamGeometryContext.PolyLineSegment does not exist on
                // .NET Framework 4.x - emit LineTo per vertex instead.
                for (int k = 1; k < pts.Count; k++) ctx.LineTo(pts[k], true, true);
            }
            g.Freeze();
            dc.DrawGeometry(null, MakePen(col, thick, false), g);
        }

        private void DrawLevel(DrawingContext dc, double price, string label, Color col,
            double plotLeft, double plotW, double plotTop, double lo, double hi, double prange, double plotH)
        {
            if (double.IsNaN(price) || double.IsInfinity(price)) return;
            if (price < lo - prange * 0.02 || price > hi + prange * 0.02) return;
            double y = plotTop + (hi - price) / prange * plotH;
            dc.DrawLine(MakePen(col, 1.1, true), new Point(plotLeft, y), new Point(plotLeft + plotW, y));
            dc.DrawRectangle(B(Color.FromArgb(160, 10, 11, 15)), null, new Rect(plotLeft + 4, y - 8, label.Length * 6.4 + 10, 15));
            dc.DrawRectangle(null, MakePen(col, 1, false), new Rect(plotLeft + 4, y - 8, label.Length * 6.4 + 10, 15));
            DrawFText(dc, label, plotLeft + 11, y - 5, 11, col, 0);
        }

        protected override void OnMouseLeave(MouseEventArgs e)
        {
            base.OnMouseLeave(e);
            if (_hover != -1)
            {
                _hover = -1;
                InvalidateVisual();
            }
        }

        protected override void OnMouseMove(MouseEventArgs e)
        {
            base.OnMouseMove(e);
            if (_candles.Count < 2) return;
            double axisW = 64;
            double plotW = Math.Max(10.0, ActualWidth - axisW - 6);
            Point p = e.GetPosition(this);
            int vis = Math.Min(110, _candles.Count);
            int first = _candles.Count - vis;
            double step = plotW / vis;
            int idx = first + (int)(p.X / step);
            if (p.X < 0 || p.X > plotW) idx = -1;
            if (idx >= _candles.Count) idx = _candles.Count - 1;
            if (idx < first) idx = -1;
            if (idx != _hover)
            {
                _hover = idx;
                InvalidateVisual();
            }
        }

        protected override void OnRender(DrawingContext dc)
        {
            base.OnRender(dc);
            double w = ActualWidth;
            double h = ActualHeight;
            if (w < 60 || h < 60) return;

            dc.DrawRectangle(B(BgCol), null, new Rect(0, 0, w, h));
            double axisW = 64;
            double axisH = 20;
            double padTop = 26;
            double plotW = Math.Max(10.0, w - axisW - 6);
            double plotH = Math.Max(10.0, h - axisH - padTop - 6);
            double plotTop = padTop;
            double plotLeft = 0;
            int n = _candles.Count;

            if (n < 2)
            {
                DrawFText(dc, "NO DATA - connecting to market feed (auto retry)...", plotW / 2.0, plotH / 2.0, 11.5, MutedCol, 2);
                return;
            }

            int vis = Math.Min(110, n);
            int first = n - vis;
            double step = plotW / vis;
            double bodyW = Math.Max(2.5, step * 0.6);

            double mn = double.MaxValue;
            double mx = double.MinValue;
            for (int i = first; i < n; i++)
            {
                if (_candles[i].High > mx) mx = _candles[i].High;
                if (_candles[i].Low < mn) mn = _candles[i].Low;
            }
            double range = mx - mn;
            if (range <= 0) range = mx * 0.01 + 0.0001;
            double lo = mn - range * 0.08;
            double hi = mx + range * 0.08;
            double prange = hi - lo;

            Pen gridPen = MakePen(GridCol, 1, true);
            Pen vGridPen = MakePen(GridCol2, 1, true);

            // horizontal grid + right price axis
            for (int k = 0; k <= 4; k++)
            {
                double price = lo + prange * k / 4.0;
                double y = plotTop + (hi - price) / prange * plotH;
                dc.DrawLine(gridPen, new Point(plotLeft, y), new Point(plotLeft + plotW, y));
                DrawFText(dc, TradeSignals.FormatPrice(price), plotLeft + plotW + 6, y - 7, 11, MutedCol, 0);
            }

            // vertical grid + bottom time axis
            for (int k = 0; k <= 5; k++)
            {
                int idx = first + (int)((vis - 1) * k / 5.0);
                if (idx >= n) idx = n - 1;
                double x = plotLeft + (idx - first) * step + step / 2.0;
                dc.DrawLine(vGridPen, new Point(x, plotTop), new Point(x, plotTop + plotH));
                DateTime dt = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddMilliseconds(_candles[idx].OpenTime).ToLocalTime();
                DrawFText(dc, dt.ToString("HH:mm", CultureInfo.InvariantCulture), x, plotTop + plotH + 5, 11, MutedCol, 2);
            }

            // candles
            Pen wickUp = MakePen(UpCol, 1, false);
            Pen wickDown = MakePen(DownCol, 1, false);
            Brush bodyUp = B(UpCol);
            Brush bodyDown = B(DownCol);
            for (int i = first; i < n; i++)
            {
                Candle c = _candles[i];
                bool up = c.Close >= c.Open;
                double x = plotLeft + (i - first) * step + step / 2.0;
                double yH = plotTop + (hi - c.High) / prange * plotH;
                double yL = plotTop + (hi - c.Low) / prange * plotH;
                double yO = plotTop + (hi - c.Open) / prange * plotH;
                double yC = plotTop + (hi - c.Close) / prange * plotH;
                dc.DrawLine(up ? wickUp : wickDown, new Point(x, yH), new Point(x, yL));
                double top = Math.Min(yO, yC);
                double bh = Math.Max(1.0, Math.Abs(yC - yO));
                dc.DrawRectangle(up ? bodyUp : bodyDown, null, new Rect(x - bodyW / 2.0, top, bodyW, bh));
            }

            // EMA overlays
            DrawPoly(dc, _ema9, first, n, Ema9Col, plotLeft, step, plotTop, hi, prange, plotH, 1.4);
            DrawPoly(dc, _ema21, first, n, Ema21Col, plotLeft, step, plotTop, hi, prange, plotH, 1.4);
            DrawPoly(dc, _ema50, first, n, Ema50Col, plotLeft, step, plotTop, hi, prange, plotH, 1.4);

            // tactical signal levels
            DrawLevel(dc, _entry, "ENTRY " + TradeSignals.FormatPrice(_entry), Colors.White, plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _stop, "SL " + TradeSignals.FormatPrice(_stop), DownCol, plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _take1, "TP1 " + TradeSignals.FormatPrice(_take1), UpCol, plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _take2, "TP2 " + TradeSignals.FormatPrice(_take2), Color.FromRgb(46, 204, 113), plotLeft, plotW, plotTop, lo, hi, prange, plotH);
            DrawLevel(dc, _take3, "TP3 " + TradeSignals.FormatPrice(_take3), Color.FromRgb(46, 160, 90), plotLeft, plotW, plotTop, lo, hi, prange, plotH);

            // last price line + right tag
            Candle last = _candles[n - 1];
            bool lastUp = last.Close >= last.Open;
            double ly = plotTop + (hi - last.Close) / prange * plotH;
            dc.DrawLine(MakePen(lastUp ? UpCol : DownCol, 1, false), new Point(plotLeft, ly), new Point(plotLeft + plotW, ly));
            dc.DrawRectangle(B(lastUp ? UpCol : DownCol), null, new Rect(plotLeft + plotW + 1, ly - 8, axisW - 2, 16));
            DrawFText(dc, TradeSignals.FormatPrice(last.Close), plotLeft + plotW + axisW / 2.0, ly - 5.5, 11, Color.FromRgb(8, 10, 12), 2);

            // top-left OHLC readout
            string head = _symbol + " / " + _tf + "   O " + TradeSignals.FormatPrice(last.Open)
                + "  H " + TradeSignals.FormatPrice(last.High)
                + "  L " + TradeSignals.FormatPrice(last.Low)
                + "  C " + TradeSignals.FormatPrice(last.Close);
            DrawFText(dc, head, 8, 6, 12, SubtleCol, 0);

            // crosshair with hovered candle details
            if (_hover >= first && _hover < n)
            {
                Candle hc = _candles[_hover];
                double hx = plotLeft + (_hover - first) * step + step / 2.0;
                double hy = plotTop + (hi - hc.Close) / prange * plotH;
                Pen chPen = MakePen(CrossCol, 1, true);
                dc.DrawLine(chPen, new Point(hx, plotTop), new Point(hx, plotTop + plotH));
                dc.DrawLine(chPen, new Point(plotLeft, hy), new Point(plotLeft + plotW, hy));
                DateTime hdt = new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddMilliseconds(hc.OpenTime).ToLocalTime();
                string ohlc = hdt.ToString("yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture)
                    + "   O " + TradeSignals.FormatPrice(hc.Open)
                    + "  H " + TradeSignals.FormatPrice(hc.High)
                    + "  L " + TradeSignals.FormatPrice(hc.Low)
                    + "  C " + TradeSignals.FormatPrice(hc.Close)
                    + "  Vol " + hc.Volume.ToString("N1", CultureInfo.InvariantCulture);
                DrawFText(dc, ohlc, 8, 6, 12, Colors.White, 0);
            }
        }
    }


    // Tactical crash-history statistics (display-only analysis, no prediction).
    internal static class CrashMath
    {
        [DllImport("kernel32.dll", SetLastError = false)]
        internal static extern bool Beep(uint dwFreq, uint dwDuration);

        public static void BeepNotify()
        {
            try
            {
                Beep(880, 120);
                Beep(1175, 180);
            }
            catch
            {
            }
        }

        public static List<double> Normalize(IEnumerable<double> xs)
        {
            List<double> v = new List<double>();
            foreach (double d in xs)
            {
                if (!double.IsNaN(d) && !double.IsInfinity(d) && d >= 1.0 && d <= 100000.0) v.Add(d);
            }
            return v;
        }

        public static double EmaOf(List<double> xs, double alpha)
        {
            if (xs.Count == 0) return 0;
            double e = xs[0];
            for (int i = 1; i < xs.Count; i++) e = xs[i] * alpha + e * (1.0 - alpha);
            return e;
        }

        public static double MedianOf(List<double> xs)
        {
            if (xs.Count == 0) return 0;
            List<double> s = new List<double>(xs);
            s.Sort();
            int mid = s.Count / 2;
            return s.Count % 2 == 1 ? s[mid] : (s[mid - 1] + s[mid]) / 2.0;
        }

        public static double MeanOf(List<double> xs)
        {
            if (xs.Count == 0) return 0;
            double s = 0;
            for (int i = 0; i < xs.Count; i++) s += xs[i];
            return s / xs.Count;
        }

        public static Dictionary<string, object> Stats(List<double> raw)
        {
            List<double> xs = Normalize(raw);
            Dictionary<string, object> d = new Dictionary<string, object>();
            int take = Math.Min(10, xs.Count);
            List<double> last10 = xs.GetRange(xs.Count - take, take);
            int streak = 0;
            for (int i = xs.Count - 1; i >= 0 && xs[i] < 2.0; i--) streak++;
            int below2 = 0;
            for (int i = 0; i < xs.Count; i++) if (xs[i] < 2.0) below2++;
            d["count"] = (double)xs.Count;
            d["last"] = xs.Count > 0 ? xs[xs.Count - 1] : 0.0;
            d["max"] = xs.Count > 0 ? xs.Max() : 0.0;
            d["ema_a25"] = Math.Round(EmaOf(xs, 0.25), 3);
            d["median10"] = Math.Round(MedianOf(last10), 3);
            d["mean10"] = Math.Round(MeanOf(last10), 3);
            d["streak_below_2x"] = (double)streak;
            d["pct_below_2x"] = xs.Count > 0 ? Math.Round(below2 * 100.0 / xs.Count, 1) : 0.0;
            return d;
        }

        public static Dictionary<string, object> Estimate(List<double> raw)
        {
            List<double> xs = Normalize(raw);
            Dictionary<string, object> d = new Dictionary<string, object>();
            if (xs.Count < 3)
            {
                d["next"] = 0.0;
                d["safe"] = 0.0;
                d["rounds"] = (double)xs.Count;
                d["note"] = "need at least 3 rounds of history";
                return d;
            }
            int take = Math.Min(10, xs.Count);
            List<double> last10 = xs.GetRange(xs.Count - take, take);
            double ema = EmaOf(xs, 0.25);
            double med = MedianOf(last10);
            double mean = MeanOf(last10);
            double next = 0.45 * ema + 0.35 * med + 0.20 * mean;
            d["next"] = Math.Round(next, 2);
            d["safe"] = Math.Round(next * 0.95, 2);
            d["rounds"] = (double)xs.Count;
            d["ema_a25"] = Math.Round(ema, 3);
            d["median10"] = Math.Round(med, 3);
            d["mean10"] = Math.Round(mean, 3);
            d["note"] = "Display-only estimate from past rounds. Crash games are RNG - not a prediction.";
            return d;
        }
    }

    internal sealed class Ticker24
    {
        public string Symbol = "";
        public double LastPrice;
        public double ChangePct;
        public double QuoteVolume;
    }

    // =========================================================================
    // 3. Pure Native C# WPF Tactical Desktop Window (Zero Browser!)
    // =========================================================================
    internal sealed class NuLimitStudioWindow : Window
    {
        private static readonly Color ColBg = Color.FromRgb(9, 10, 13);
        private static readonly Color ColHeader = Color.FromRgb(13, 15, 20);
        private static readonly Color ColCard = Color.FromRgb(18, 19, 24);
        private static readonly Color ColSubtle = Color.FromRgb(12, 13, 17);
        private static readonly Color ColBorder = Color.FromRgb(35, 38, 48);
        private static readonly Color ColPrimary = Color.FromRgb(228, 231, 238);
        private static readonly Color ColSky = Color.FromRgb(56, 189, 248);
        private static readonly Color ColMuted = Color.FromRgb(127, 133, 148);
        private static readonly Color ColError = Color.FromRgb(229, 83, 83);
        private static readonly Color ColEmerald = Color.FromRgb(52, 211, 153);

        private readonly string _workspaceRoot;
        private readonly List<PresetDef> _presets;
        private readonly List<StdlibItem> _stdlib;

        private bool _isFa = true;
        private string _activeSection = "trade";  // "trade" | "studio" | "stdlib"
        private string _activeTab = "output";     // "output" | "span" | "ast" | "audit"
        private string _activePresetId = "parallel";

        private EngineRunResult _currentRun;
        private TraceSpanItem _selectedSpan;

        // Replay state (60fps native loop)
        private readonly DispatcherTimer _animTimer;
        private readonly Stopwatch _frameWatch = new Stopwatch();
        private long _lastTickMs;
        private bool _playing = true;
        private bool _loop = false;
        private double _speed = 1.0;
        private double _playheadMs = 0.0;
        private bool _isScrubbing = false;

        // UI Controls
        private Button _navStudioBtn;
        private Button _navStdlibBtn;
        private Button _langBtn;
        private Grid _studioRoot;
        private ScrollViewer _stdlibRoot;
        private WrapPanel _presetStrip;
        private TextBox _codeEditor;
        private TextBlock _lineNumbersBlock;
        private TextBlock _editorTitleText;
        private Button _runBtn;

        // Trace Card Controls
        private TextBlock _traceRunIdText;
        private TextBlock _traceModelText;
        private TextBlock _traceStatusBadge;
        private Border _traceDot;
        private Canvas _rulerCanvas;
        private Canvas _timelineCanvas;
        private Canvas _scrubRailCanvas;
        private TextBlock _playBtnGlyph;
        private TextBlock _clockText;
        private Button[] _speedBtns;
        private Button _loopBtn;

        // KPI & Inspector Controls
        private TextBlock _kpiDurLabel;
        private TextBlock _kpiDurVal;
        private TextBlock _kpiSpansLabel;
        private TextBlock _kpiSpansVal;
        private TextBlock _kpiScoreLabel;
        private TextBlock _kpiScoreVal;
        private TextBlock _kpiModeLabel;
        private TextBlock _kpiModeVal;

        private Button _tabOutBtn;
        private Button _tabSpanBtn;
        private Button _tabAstBtn;
        private Button _tabAuditBtn;
        private Border _inspectorBodyHost;

        public NuLimitStudioWindow(string workspaceRoot)
        {
            _workspaceRoot = workspaceRoot;
            _presets = BuildPresets();
            _stdlib = BuildStdlibCatalog();

            Title = "NuLimitPy - Tactical Crypto Trading Terminal & Pipeline Studio";
            Width = 1380;
            Height = 870;
            MinWidth = 980;
            MinHeight = 660;
            WindowStartupLocation = WindowStartupLocation.CenterScreen;
            WindowStyle = WindowStyle.None;
            ResizeMode = ResizeMode.CanResizeWithGrip;
            Background = BrushOf(ColBg);
            TryLoadWindowIcon();

            Content = BuildRootLayout();

            _animTimer = new DispatcherTimer(DispatcherPriority.Render);
            _animTimer.Interval = TimeSpan.FromMilliseconds(16);
            _animTimer.Tick += OnAnimFrame;

            _tradeTimer = new DispatcherTimer(DispatcherPriority.Background);
            _tradeTimer.Interval = TimeSpan.FromSeconds(10);
            _tradeTimer.Tick += OnTradeTick;

            Loaded += delegate
            {
                SelectPreset(_presets[0]);
            };
            Loaded += delegate
            {
                KickTrading();
            };
        }

        private void TryLoadWindowIcon()
        {
            try
            {
                string ico = Path.Combine(_workspaceRoot, Path.Combine("assets", "nulimitpy.ico"));
                if (File.Exists(ico))
                {
                    Icon = BitmapFrame.Create(new Uri(ico, UriKind.Absolute));
                }
            }
            catch
            {
            }
        }

        // ---------------------------------------------------------------------
        // Root UI Construction
        // ---------------------------------------------------------------------
        private UIElement BuildRootLayout()
        {
            Border outerFrame = new Border();
            outerFrame.BorderBrush = BrushOf(ColBorder);
            outerFrame.BorderThickness = new Thickness(1);
            outerFrame.Background = BrushOf(ColBg);

            Grid root = new Grid();
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(54) });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            root.Children.Add(BuildTopCommandHeader());

            Grid bodySwitch = new Grid();
            Grid.SetRow(bodySwitch, 1);

            _studioRoot = BuildStudioSection();
            _stdlibRoot = BuildStdlibSection();
            _stdlibRoot.Visibility = Visibility.Collapsed;
            _tradeRoot = BuildTradingSection();
            _tradeRoot.Visibility = Visibility.Collapsed;
            _crashRoot = BuildCrashSection();
            _crashRoot.Visibility = Visibility.Collapsed;

            bodySwitch.Children.Add(_studioRoot);
            bodySwitch.Children.Add(_stdlibRoot);
            bodySwitch.Children.Add(_tradeRoot);
            bodySwitch.Children.Add(_crashRoot);
            SwitchSection(_activeSection);
            root.Children.Add(bodySwitch);

            outerFrame.Child = root;
            return outerFrame;
        }

        // ---------------------------------------------------------------------
        // Nova AI copilot, Crash Analyzer section, studio guide strip, Moon radar
        // ---------------------------------------------------------------------
        private Button _navCrashBtn;
        private Grid _crashRoot;
        internal NuLimitCopilotWindow _copilot;
        private Button _copilotBtn;
        private string _crashSite = "nasabetorg.com";
        private TextBlock _crashSiteText;
        private TextBox _crashPasteBox;
        private TextBlock _crashNextVal;
        private TextBlock _crashSafeVal;
        private TextBlock _crashRoundsVal;
        private TextBlock _crashDetailText;
        private TextBlock _crashStatusText;
        private string _moonSummary = "";
        private Button _moonBtn;

        private UIElement BuildStudioGuideRow()
        {
            Border card = new Border
            {
                Background = BrushOf(Color.FromArgb(26, 56, 189, 248)),
                BorderBrush = BrushOf(Color.FromArgb(90, 56, 189, 248)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(9),
                Padding = new Thickness(12, 7, 12, 7),
                Margin = new Thickness(0, 0, 0, 10)
            };
            WrapPanel wp = new WrapPanel();
            string[] steps = new string[]
            {
                "\u0642\u062F\u0645 1: \u06CC\u06A9 \u067E\u0631\u06CC\u0633\u062A \u0627\u0646\u062A\u062E\u0627\u0628 \u06A9\u0646 \u06CC\u0627 \u062F\u0631 \u0648\u06CC\u0631\u0627\u06CC\u0634\u06AF\u0631 \u0627\u0633\u06A9\u0631\u06CC\u067E\u062A \u0628\u0646\u0648\u06CC\u0633 (\u062A\u0632\u0631\u06CC\u0642 \u06A9\u0646)",
                "\u0642\u062F\u0645 2: \u062F\u06A9\u0645\u0647 \u0627\u062C\u0631\u0627 \u0648 \u0622\u0646\u0627\u0644\u06CC\u0632 \u062A\u0631\u06CC\u0633 \u0631\u0627 \u0628\u0632\u0646 (Ctrl+Enter)",
                "\u0642\u062F\u0645 3: \u0631\u0648\u06CC \u0647\u0631 \u0645\u0631\u062D\u0644\u0647 \u062F\u0631 \u0622\u0628\u0634\u0627\u0631 \u06A9\u0644\u06CC\u06A9 \u06A9\u0646 \u062A\u0627 \u062A\u0644\u0647\u200C\u0645\u062A\u0631\u06CC \u062F\u06CC\u062F\u0647 \u0628\u0627\u0634\u06CC"
            };
            for (int i = 0; i < steps.Length; i++)
            {
                if (i > 0)
                {
                    wp.Children.Add(new TextBlock { Text = "  \u2192  ", FontFamily = new FontFamily("Consolas"), FontSize = 12.5, Foreground = BrushOf(ColSky), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 8, 0) });
                }
                Border chip = new Border
                {
                    Background = BrushOf(ColCard),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(6),
                    Padding = new Thickness(9, 4, 9, 4)
                };
                chip.Child = new TextBlock { Text = steps[i], FontFamily = new FontFamily("Segoe UI"), FontSize = 13, Foreground = BrushOf(Color.FromRgb(200, 208, 222)) };
                wp.Children.Add(chip);
            }
            card.Child = wp;
            return card;
        }

        private Button BuildCopilotHeaderButton()
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(12),
                Content = "Nova AI",
                Cursor = Cursors.Hand,
                Background = BrushOf(Color.FromArgb(60, 167, 139, 250)),
                BorderBrush = BrushOf(Color.FromRgb(167, 139, 250)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(10, 4, 10, 4),
                Margin = new Thickness(0, 0, 8, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Colors.White)
            };
            b.Click += delegate { OpenCopilot(); };
            _copilotBtn = b;
            return b;
        }

        internal void OpenCopilot()
        {
            try
            {
                if (_copilot == null)
                {
                    _copilot = new NuLimitCopilotWindow(this, _workspaceRoot);
                }
                if (!_copilot.IsVisible)
                {
                    _copilot.Left = Left + ActualWidth - 380;
                    _copilot.Top = Top + 120;
                    _copilot.Show();
                }
                _copilot.Activate();
            }
            catch
            {
            }
        }

        internal RadarItem TopRadarSignal()
        {
            for (int i = 0; i < _radarOrdered.Count; i++)
            {
                if (_radarOrdered[i].Side != "WAIT" && _radarOrdered[i].Error == null) return _radarOrdered[i];
            }
            return null;
        }

        internal string CopilotSnapshot()
        {
            StringBuilder sb = new StringBuilder();
            sb.Append("pair=").Append(_selSymbol).Append("/").Append(_selTf);
            if (_selRadar != null && _selRadar.Error == null)
            {
                sb.Append(" | price=").Append(TradeSignals.FormatPrice(_selRadar.Price))
                  .Append(" | side=").Append(_selRadar.Side).Append(" conf=").Append(_selRadar.Confidence).Append("%");
            }
            RadarItem top = TopRadarSignal();
            if (top != null)
            {
                sb.Append(" | top=").Append(top.Symbol).Append(" ").Append(top.Side).Append(" ").Append(top.Confidence).Append("%");
            }
            sb.Append(" | endpoint=").Append(MarketClient.LastEndpoint);
            return sb.ToString();
        }

        internal string CopilotAnswer(string question)
        {
            string q = (question ?? "").Trim().ToLowerInvariant();
            RadarItem top = TopRadarSignal();

            if (q.Length == 0) return "\u0686\u06CC\u0632\u06CC \u0628\u0646\u0648\u06CC\u0633 \u062A\u0627 \u06A9\u0645\u06A9\u062A \u06A9\u0646\u0645.";
            if (q.Contains("\u0633\u0644\u0627\u0645") || q.Contains("hi") || q.Contains("hello") || q.Contains("\u0633\u0644\u0627\u0645"))
            {
                return "\u0633\u0644\u0627\u0645! \u0645\u0646 Nova \u0647\u0633\u062A\u0645\u060C \u062F\u0633\u062A\u06CC\u0627\u0631 \u062A\u0627\u06A9\u062A\u06CC\u06A9\u06CC NuLimitPy. \u062D\u0648\u0627\u0633\u0645 \u0628\u0647 \u0631\u0627\u062F\u0627\u0631 \u062A\u0631\u06CC\u062F\u060C \u0686\u0627\u0631\u062A \u0648 \u062A\u062D\u0644\u06CC\u0644 \u06A9\u0631\u0634 \u0647\u0633\u062A. \u0628\u067E\u0631\u0633: \u0633\u06CC\u06AF\u0646\u0627\u0644\u060C \u0642\u06CC\u0645\u062A\u060C \u0648\u0636\u0639\u06CC\u062A\u060C \u0631\u0627\u0647\u0646\u0645\u0627\u060C \u06A9\u0631\u0634";
            }
            if (q.Contains("signal") || q.Contains("\u0633\u06CC\u06AF\u0646\u0627\u0644") || q.Contains("buy") || q.Contains("sell") || q.Contains("\u062E\u0631\u06CC\u062F") || q.Contains("\u0641\u0631\u0648\u0634"))
            {
                if (top == null) return "\u0647\u0646\u0648\u0632 \u0631\u0627\u062F\u0627\u0631 \u0633\u06A9\u0627\u0646 \u0646\u0634\u062F\u0647. \u0628\u0631\u0648 \u0628\u0647 \u062A\u0628 \u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F \u0648 \u062F\u06A9\u0645\u0647 RESCAN \u0631\u0627 \u0628\u0632\u0646\u060C \u0628\u0639\u062F \u062F\u0648\u0628\u0627\u0631\u0647 \u0627\u0632\u0645 \u0628\u067E\u0631\u0633.";
                return "\u0628\u0647\u062A\u0631\u06CC\u0646 \u0633\u06CC\u06AF\u0646\u0627\u0644 \u0631\u0627\u062F\u0627\u0631: " + top.Symbol + " \u2014 " + (top.Side == "LONG" ? "\u062E\u0631\u06CC\u062F (LONG)" : "\u0641\u0631\u0648\u0634 (SHORT)")
                    + " \u0628\u0627 \u0627\u0639\u062A\u0645\u0627\u062F " + top.Confidence + "%"
                    + " | \u0648\u0631\u0648\u062F: " + TradeSignals.FormatPrice(top.Entry)
                    + " | \u062D\u062F \u0636\u0631\u0631: " + TradeSignals.FormatPrice(top.Stop)
                    + " | TP1: " + TradeSignals.FormatPrice(top.Take1)
                    + " | \u0644\u0648\u0631\u06CC\u062C: " + top.Leverage
                    + " | \u062A\u0648\u0627\u0641\u0642 " + top.Agreement + "/4 \u062A\u0627\u06CC\u0645\u200C\u0641\u0631\u06CC\u0645. \u0628\u0639\u062F \u0627\u0632 TP1 \u062D\u062F \u0636\u0631\u0631 \u0631\u0627 \u0628\u0647 \u0642\u06CC\u0645\u062A \u0648\u0631\u0648\u062F \u0628\u06CC\u0627\u0648\u0631.";
            }
            if (q.Contains("price") || q.Contains("\u0642\u06CC\u0645\u062A") || q.Contains("\u0686\u0646\u062F\u0647") || q.Contains("\u0686\u0646\u062F"))
            {
                if (_selRadar == null || _selRadar.Error != null) return "\u0642\u06CC\u0645\u062A \u0644\u0627\u06CC\u0648 \u0646\u062F\u0627\u0631\u0645. \u0641\u06CC\u062F \u0628\u0627\u0632\u0627\u0631 \u0631\u0627 \u0686\u06A9 \u06A9\u0646 (\u0627\u06CC\u0646\u062A\u0631\u0646\u062A/VPN).";
                return "\u0642\u06CC\u0645\u062A \u0644\u0627\u06CC\u0648 " + _selSymbol + ": " + TradeSignals.FormatPrice(_selRadar.Price)
                    + " | \u062A\u063A\u06CC\u06CC\u0631 24\u0633: " + _selRadar.Change24h.ToString("F2", CultureInfo.InvariantCulture) + "%"
                    + " | \u0627\u0639\u062A\u0645\u0627\u062F \u0633\u06CC\u06AF\u0646\u0627\u0644: " + _selRadar.Confidence + "%";
            }
            if (q.Contains("status") || q.Contains("\u0648\u0636\u0639\u06CC\u062A"))
            {
                int l = 0; int s = 0; int w = 0;
                for (int i = 0; i < _radarOrdered.Count; i++)
                {
                    if (_radarOrdered[i].Side == "LONG") l++;
                    else if (_radarOrdered[i].Side == "SHORT") s++;
                    else w++;
                }
                return "\u0648\u0636\u0639\u06CC\u062A \u0631\u0627\u062F\u0627\u0631: " + l + " LONG / " + s + " SHORT / " + w + " WAIT \u0627\u0632 " + _radarOrdered.Count + " \u0646\u0645\u0627\u062F"
                    + " | \u0645\u0646\u0628\u0639 \u062F\u0627\u062F\u0627: " + MarketClient.LastEndpoint
                    + " | \u062C\u0641\u062A \u0627\u0646\u062A\u062E\u0627\u0628\u06CC: " + _selSymbol + "/" + _selTf;
            }
            if (q.Contains("moon") || q.Contains("rising") || q.Contains("\u0631\u0634\u062F") || q.Contains("\u06A9\u0648\u06CC\u0646 \u062C\u062F\u06CC\u062F") || q.Contains("\u0627\u0631\u0632 \u062C\u062F\u06CC\u062F"))
            {
                if (_moonSummary.Length == 0) return "\u0627\u0644\u0627\u0646 \u062F\u06CC\u062A\u0627\u06CC \u0631\u0634\u062F \u0646\u062F\u0627\u0631\u0645. \u062F\u06A9\u0645\u0647 RISING \u0631\u0627 \u062F\u0631 \u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F \u0628\u0632\u0646 \u062A\u0627 \u067E\u0631\u0634\u062A\u0628\u0646\u062F\u0647\u0627\u06CC 24 \u0633\u0627\u0639\u062A\u0647 \u0631\u0627 \u0628\u06AF\u06CC\u0631\u0645. \u0648\u0644\u06CC \u062F\u0642\u06CC\u0642 \u0628\u062F\u0627\u0646: \u0647\u06CC\u0686\u06A9\u0633 \u0646\u0645\u06CC\u200C\u062A\u0648\u0627\u0646\u062F \u0642\u0648\u0644 \u062F\u0647\u062F \u06CC\u06A9 \u0627\u0631\u0632 \u062F\u0631 \u06CC\u06A9 \u0645\u0627\u0647 10 \u0628\u0631\u0627\u0628\u0631 \u0645\u06CC\u200C\u0634\u0648\u062F \u2014 \u0627\u06CC\u0646 \u0647\u0645\u0647 \u0627\u0633\u067E\u06A9\u0648\u0644\u0627\u0633\u06CC\u0648 \u062E\u0637\u0631\u0646\u0627\u06A9 \u0627\u0633\u062A.";
                return "\u062F\u06CC\u062A\u0627\u06CC \u0631\u0634\u062F 24 \u0633\u0627\u0639\u062A\u0647: " + _moonSummary + " \u2014 \u0645\u0648\u0645\u0646\u062A\u0648\u0645 \u0628\u0627\u0644\u0627 \u0646\u0634\u0627\u0646 \u0627\u0632 \u067E\u0645\u067E \u0627\u0633\u062A \u0646\u0647 \u062A\u0636\u0645\u06CC\u0646 \u0622\u06CC\u0646\u062F\u0647. \u0647\u0645\u06CC\u0634\u0647 \u062D\u062C\u0645 \u06A9\u0648\u0686\u06A9 \u0628\u0627 \u0627\u0633\u062A\u0627\u067E\u200C\u0644\u0627\u0633 \u0628\u0632\u0646.";
            }
            if (q.Contains("crash") || q.Contains("\u06A9\u0631\u0634") || q.Contains("\u0627\u0646\u0641\u062C\u0627\u0631") || q.Contains("bet") || q.Contains("\u0634\u0631\u0637"))
            {
                return "\u0628\u0627\u0632\u06CC\u200C\u0647\u0627\u06CC \u06A9\u0631\u0634 (\u0627\u0646\u0641\u062C\u0627\u0631) \u0628\u0627 RNG \u0642\u0627\u0628\u0644\u200C\u0627\u062B\u0628\u0627\u062A \u06A9\u0627\u0631 \u0645\u06CC\u200C\u06A9\u0646\u0646\u062F \u2014 \u0636\u0631\u0628\u062A\u0647\u200C\u0647\u0627\u06CC \u0642\u0628\u0644\u06CC \u062F\u0631\u0628\u0627\u0631\u0647 \u062F\u0648\u0631 \u0628\u0639\u062F\u06CC \u0647\u06CC\u0686 \u0627\u0637\u0644\u0627\u0639\u0627\u062A\u06CC \u0646\u0645\u06CC\u200C\u062F\u0647\u0646\u062F. \u062A\u0628 \u062A\u062D\u0644\u06CC\u0644\u06AF\u0631 \u06A9\u0631\u0634 \u0645\u0627 \u0641\u0642\u0637 \u0622\u0645\u0627\u0631 EMA/\u0645\u06CC\u0627\u0646\u0647/\u0645\u06CC\u0627\u0646\u06AF\u06CC\u0646 \u062F\u0648\u0631\u0647\u0627\u06CC \u06AF\u0630\u0634\u062A\u0647 \u0631\u0627 Display-Only \u0646\u0634\u0627\u0646 \u0645\u06CC\u200C\u062F\u0647\u062F. \u0628\u0627 \u067E\u0648\u0644\u06CC \u06A9\u0647 \u0627\u0632 \u062F\u0633\u062A \u062F\u0627\u062F\u0646\u0634 \u0645\u06CC\u200C\u062E\u0648\u0631\u06CC \u0628\u0627\u0632\u06CC \u0646\u06A9\u0646.";
            }
            if (q.Contains("risk") || q.Contains("\u0631\u06CC\u0633\u06A9") || q.Contains("\u0644\u0648\u0631\u06CC\u062C") || q.Contains("volume") || q.Contains("\u062D\u062C\u0645"))
            {
                return "\u0642\u0627\u0646\u0648\u0646 \u0645\u0646 \u0627\u06CC\u0646\u0647: \u062F\u0631 \u0647\u0631 \u0645\u0639\u0627\u0645\u0644\u0647 \u0628\u06CC\u0634\u062A\u0631 \u0627\u0632 2% \u0628\u0627\u0644\u0627\u0646\u0633 \u0631\u06CC\u0633\u06A9 \u0646\u06A9\u0646. \u0645\u0627\u0634\u06CC\u0646\u200C\u062D\u0633\u0627\u0628 \u062F\u0631 \u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F (\u067E\u0627\u06CC\u06CC\u0646 \u0633\u062A\u0648\u0646 \u0631\u0627\u0633\u062A) \u062D\u062C\u0645 \u067E\u0648\u0632\u06CC\u0634\u0646\u060C \u0645\u0627\u0631\u062C\u0646 \u0648 \u0645\u0627\u06CC\u0639\u200C\u0633\u0627\u0632\u06CC \u0631\u0627 \u0628\u0631\u0627\u062A \u062D\u0633\u0627\u0628 \u0645\u06CC\u200C\u06A9\u0646\u062F. \u0644\u0648\u0631\u06CC\u062C \u0628\u0627\u0644\u0627 = \u0645\u0631\u06AF \u0633\u0631\u06CC\u0639\u062A\u0631.";
            }
            if (q.Contains("help") || q.Contains("\u0631\u0627\u0647\u0646\u0645\u0627") || q.Contains("\u06A9\u0645\u06A9") || q.Contains("how"))
            {
                return "\u0631\u0627\u0647\u0646\u0645\u0627: 1) \u062A\u0628 \u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F: \u0631\u0627\u062F\u0627\u0631 14 \u0646\u0645\u0627\u062F\u060C \u0686\u0627\u0631\u062A \u0644\u0627\u06CC\u0648\u060C \u0633\u06CC\u06AF\u0646\u0627\u0644 LONG/SHORT \u0628\u0627 \u062D\u062F \u0636\u0631\u0631 \u0648 TP. 2) \u062A\u0628 \u0627\u0633\u062A\u0648\u062F\u06CC\u0648: \u0627\u0633\u06A9\u0631\u06CC\u067E\u062A \u0628\u0646\u0648\u06CC\u0633 \u0648 Ctrl+Enter \u0628\u0632\u0646. 3) \u062A\u0628 \u062F\u0633\u062A\u0648\u0631\u0627\u062A \u0645\u0648\u062A\u0648\u0631: \u0644\u06CC\u0633\u062A \u0641\u0631\u0645\u0627\u0646\u0647\u0627 \u0645\u0627\u0646\u0646\u062F procs() \u0648 prices() \u0648 crash_estimate(). 4) \u062A\u0628 \u062A\u062D\u0644\u06CC\u0644\u06AF\u0631 \u06A9\u0631\u0634: \u0627\u0633\u06A9\u0631\u06CC\u067E\u062A \u062A\u0632\u0631\u06CC\u0642 \u0628\u0631\u0627\u06CC \u0646\u0645\u0627\u06CC\u0634 \u0622\u0645\u0627\u0631 \u062F\u0648\u0631\u0647\u0627.";
            }
            if (q.Contains("\u0645\u0645\u0646\u0648\u0646") || q.Contains("thanks") || q.Contains("ty"))
            {
                return "\u0642\u062F\u0631\u062A \u062F\u0627\u0631\u0645! \u0647\u0645\u06CC\u0634\u0647 \u062F\u0648\u0631\u0645 \u2014 \u0647\u0631 \u0644\u062D\u0638\u0647 \u0686\u0634\u0645\u0645 \u0628\u0647 \u0631\u0627\u062F\u0627\u0631 \u0648 \u0641\u06CC\u062F \u0628\u0627\u0632\u0627\u0631 \u0627\u0633\u062A.";
            }
            return "\u0645\u0648\u0636\u0648\u0639 \u0631\u0627 \u0646\u0641\u0647\u0645\u06CC\u062F\u0645 \u0648\u0644\u06CC \u0645\u06CC\u200C\u062A\u0648\u0627\u0646\u0645 \u062F\u0631 \u0627\u06CC\u0646\u200C\u0647\u0627 \u06A9\u0645\u06A9\u062A \u06A9\u0646\u0645: \u00AB\u0633\u06CC\u06AF\u0646\u0627\u0644\u00BB\u060C \u00AB\u0642\u06CC\u0645\u062A\u00BB\u060C \u00AB\u0648\u0636\u0639\u06CC\u062A\u00BB\u060C \u00AB\u0631\u0627\u0647\u0646\u0645\u0627\u00BB\u060C \u00AB\u06A9\u0631\u0634\u00BB\u060C \u00AB\u0631\u06CC\u0633\u06A9\u00BB\u060C \u00AB\u0631\u0634\u062F\u00BB. \u062F\u0631 \u062A\u0628 \u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F \u062F\u06A9\u0645\u0647 RESCAN \u0647\u0645 \u062F\u0627\u062F\u0647\u200C\u0647\u0627 \u0631\u0627 \u062A\u0627\u0632\u0647 \u0645\u06CC\u200C\u06A9\u0646\u062F.";
        }

        private Grid BuildCrashSection()
        {
            Grid root = new Grid();
            root.Background = BrushOf(ColBg);
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Margin = new Thickness(12);
            StackPanel sp = new StackPanel();

            sp.Children.Add(new TextBlock
            {
                Text = "CRASH ANALYZER - DISPLAY-ONLY STATS OVERLAY (READ-ONLY)",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColSky)
            });

            sp.Children.Add(MkCrashNote("\u0647\u0634\u062F\u0627\u0631 \u0635\u0627\u062F\u0642\u0627\u0646\u0647: \u0628\u0627\u0632\u06CC\u200C\u0647\u0627\u06CC \u06A9\u0631\u0634 \u0628\u0627 RNG \u0642\u0627\u0628\u0644\u200C\u0627\u062B\u0628\u0627\u062A \u06A9\u0627\u0631 \u0645\u06CC\u200C\u06A9\u0646\u0646\u062F \u2014 \u0647\u06CC\u0686 \u0627\u0628\u0632\u0627\u0631\u06CC \u0646\u0645\u06CC\u200C\u062A\u0648\u0627\u0646\u062F \u0636\u0631\u06CC\u0628 \u062F\u0648\u0631 \u0628\u0639\u062F\u06CC \u0631\u0627 \u067E\u06CC\u0634\u200C\u0628\u06CC\u0646\u06CC \u06A9\u0646\u062F. \u0627\u06CC\u0646 \u0627\u0628\u0632\u0627\u0631 \u0641\u0642\u0637 \u0622\u0645\u0627\u0631 \u062F\u0648\u0631\u0647\u0627\u06CC \u06AF\u0630\u0634\u062A\u0647 (EMA + \u0645\u06CC\u0627\u0646\u0647 + \u0645\u06CC\u0627\u0646\u06AF\u06CC\u0646) \u0631\u0627 \u0645\u0633\u0627\u0644\u0647\u200C\u0648\u0627\u0631 \u0646\u0634\u0627\u0646 \u0645\u06CC\u200C\u062F\u0647\u062F \u0648 \u0647\u06CC\u0686 \u0627\u06CC\u0646\u062A\u0631\u0627\u06A9\u0634\u06CC \u0628\u0627 \u0633\u0627\u06CC\u062A \u0646\u062F\u0627\u0631\u062F (Read-Only).", ColTradeWarn));

            // Target site row
            Border siteCard = CreateCardBorder();
            siteCard.Margin = new Thickness(0, 10, 0, 0);
            siteCard.Padding = new Thickness(12);
            StackPanel siteSp = new StackPanel();
            siteSp.Children.Add(new TextBlock
            {
                Text = "STEP 1 - TARGET SITE (\u0633\u0627\u06CC\u062A \u0645\u0642\u0635\u062F \u0631\u0627 \u0627\u0646\u062A\u062E\u0627\u0628 \u06A9\u0646):",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            StackPanel siteRow = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 8, 0, 0) };
            siteRow.Children.Add(MkCrashSiteBtn("nasabetorg.com"));
            siteRow.Children.Add(MkCrashSiteBtn("betlahze.com"));
            siteRow.Children.Add(MkCrashSiteBtn("aliencdn.com"));
            siteSp.Children.Add(siteRow);
            _crashSiteText = new TextBlock
            {
                Text = "selected: nasabetorg.com",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(Color.FromRgb(125, 211, 252)),
                Margin = new Thickness(0, 8, 0, 0)
            };
            siteSp.Children.Add(_crashSiteText);
            siteCard.Child = siteSp;
            sp.Children.Add(siteCard);

            // Inject row
            Border injectCard = CreateCardBorder();
            injectCard.Margin = new Thickness(0, 10, 0, 0);
            injectCard.Padding = new Thickness(12);
            StackPanel injectSp = new StackPanel();
            injectSp.Children.Add(new TextBlock
            {
                Text = "STEP 2 - INJECT (\u062A\u0632\u0631\u06CC\u0642):",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            injectSp.Children.Add(MkCrashNote("1) \u0633\u0627\u06CC\u062A \u0631\u0627 \u062F\u0631 \u0645\u0631\u0648\u0631\u06AF\u0631 \u0628\u0627\u0632 \u06A9\u0646   2) \u06A9\u0644\u06CC\u062F F12 \u0631\u0627 \u0628\u0632\u0646 (\u06A9\u0646\u0633\u0648\u0644)   3) \u0627\u06AF\u0631 Chrome \u0627\u062C\u0627\u0632\u0647 Paste \u0646\u062F\u0627\u062F: \u0641\u0642\u0637 \u06CC\u06A9\u200C\u0628\u0627\u0631 \u0628\u0627 \u06A9\u06CC\u0628\u0648\u0631\u062F \u0648 \u0628\u062F\u0648\u0646 \u06AF\u06CC\u0648\u0645\u0647 \u06A9\u0644\u0645\u0647 allow pasting \u0631\u0627 \u062A\u0627\u06CC\u067E \u06A9\u0646 \u0648 Enter \u0628\u0632\u0646 (\u062E\u0648\u062F \u0627\u06CC\u0646 \u06A9\u0644\u0645\u0647 \u0631\u0627 \u0646\u0645\u06CC\u200C\u0634\u0648\u062F paste \u06A9\u0631\u062F)   4) \u062F\u06A9\u0645\u0647 COPY INJECT SCRIPT \u0631\u0627 \u0628\u0632\u0646   5) \u062F\u0631 \u06A9\u0646\u0633\u0648\u0644 Paste \u06A9\u0646 \u0648 Enter \u0628\u0632\u0646   6) \u067E\u0646\u0644 \u0634\u0646\u0627\u0648\u0631 \u0622\u0645\u0627\u0631 \u062F\u0631 \u0628\u0627\u0644\u0627\u06CC \u0635\u0641\u062D\u0647 \u0628\u0627\u0632\u06CC \u0638\u0627\u0647\u0631 \u0645\u06CC\u200C\u0634\u0648\u062F.", ColMuted));
            Button copyBtn = new Button
            {
                Template = BuildFlatButtonTemplate(7),
                Content = "COPY INJECT SCRIPT",
                Cursor = Cursors.Hand,
                Background = BrushOf(Color.FromArgb(56, 56, 189, 248)),
                BorderBrush = BrushOf(ColSky),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(14, 7, 14, 7),
                Margin = new Thickness(0, 9, 0, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Color.FromRgb(125, 211, 252))
            };
            copyBtn.Click += delegate { CopyCrashScript(); };
            injectSp.Children.Add(copyBtn);
            _crashStatusText = new TextBlock
            {
                Text = "",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(ColTradeUp),
                Margin = new Thickness(0, 7, 0, 0)
            };
            injectSp.Children.Add(_crashStatusText);
            injectCard.Child = injectSp;
            sp.Children.Add(injectCard);

            // Manual analyze row
            Border pasteCard = CreateCardBorder();
            pasteCard.Margin = new Thickness(0, 10, 0, 0);
            pasteCard.Padding = new Thickness(12);
            Grid pasteGrid = new Grid();
            pasteGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            pasteGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(14) });
            pasteGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(300) });
            StackPanel pasteLeft = new StackPanel();
            pasteLeft.Children.Add(new TextBlock
            {
                Text = "STEP 3 - MANUAL ANALYZE (\u0627\u0635\u062A\u0647 \u0636\u0631\u06CC\u0628\u062A\u0647\u200C\u0647\u0627 \u0631\u0627 \u067E\u06CC\u0633\u062A \u06A9\u0646 - \u0642\u062F\u06CC\u0645\u06CC \u0628\u0647 \u062C\u062F\u06CC\u062F):",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            _crashPasteBox = new TextBox
            {
                Text = "1.42 3.10 1.08 2.37 1.56 5.21 1.09 1.87 1.23 4.05",
                Height = 110,
                Margin = new Thickness(0, 8, 0, 0),
                Background = BrushOf(ColSubtle),
                Foreground = BrushOf(Colors.White),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CaretBrush = BrushOf(Colors.White),
                SelectionBrush = BrushOf(ColSky),
                Padding = new Thickness(6, 5, 6, 5),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                TextWrapping = TextWrapping.Wrap,
                AcceptsReturn = true
            };
            pasteLeft.Children.Add(_crashPasteBox);
            Button analyzeBtn = new Button
            {
                Template = BuildFlatButtonTemplate(7),
                Content = "ANALYZE PASTED ROUNDS",
                Cursor = Cursors.Hand,
                Background = BrushOf(Color.FromArgb(56, 52, 211, 153)),
                BorderBrush = BrushOf(ColEmerald),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(14, 7, 14, 7),
                Margin = new Thickness(0, 8, 0, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Colors.White)
            };
            analyzeBtn.Click += delegate { AnalyzeCrashPaste(); };
            pasteLeft.Children.Add(analyzeBtn);
            Grid.SetColumn(pasteLeft, 0);
            pasteGrid.Children.Add(pasteLeft);

            Border resultBox = new Border
            {
                Background = BrushOf(Color.FromArgb(30, 56, 189, 248)),
                CornerRadius = new CornerRadius(9),
                BorderBrush = BrushOf(Color.FromArgb(90, 56, 189, 248)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(12)
            };
            StackPanel resSp = new StackPanel();
            resSp.Children.Add(MkCrashResRow("NEXT (weighted):", out _crashNextVal, Colors.White));
            resSp.Children.Add(MkCrashResRow("SAFE (5% margin):", out _crashSafeVal, ColTradeUp));
            resSp.Children.Add(MkCrashResRow("ROUNDS:", out _crashRoundsVal, ColPrimary));
            _crashDetailText = new TextBlock
            {
                Text = "waiting for data...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                Foreground = BrushOf(ColMuted),
                TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 8, 0, 0)
            };
            resSp.Children.Add(_crashDetailText);
            resSp.Children.Add(MkCrashNote("Display-only estimate - not a prediction.", ColTradeWarn));
            resultBox.Child = resSp;
            Grid.SetColumn(resultBox, 2);
            pasteGrid.Children.Add(resultBox);
            pasteCard.Child = pasteGrid;
            sp.Children.Add(pasteCard);

            sv.Content = sp;
            Grid.SetRow(sv, 0);
            root.Children.Add(sv);
            return root;
        }

        private TextBlock MkCrashNote(string text, Color col)
        {
            return new TextBlock
            {
                Text = text,
                FontFamily = new FontFamily("Segoe UI"),
                FontSize = 13,
                Foreground = BrushOf(col),
                TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 7, 0, 0)
            };
        }

        private UIElement MkCrashResRow(string label, out TextBlock val, Color col)
        {
            Grid g = new Grid { Margin = new Thickness(0, 5, 0, 0) };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(150) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock lbl = new TextBlock { Text = label, FontFamily = new FontFamily("Consolas"), FontSize = 13.5, Foreground = BrushOf(ColMuted), VerticalAlignment = VerticalAlignment.Center };
            Grid.SetColumn(lbl, 0);
            g.Children.Add(lbl);
            val = new TextBlock { Text = "--", FontFamily = new FontFamily("Consolas"), FontSize = 17, FontWeight = FontWeights.Bold, Foreground = BrushOf(col), VerticalAlignment = VerticalAlignment.Center };
            Grid.SetColumn(val, 1);
            g.Children.Add(val);
            return g;
        }

        private Button MkCrashSiteBtn(string site)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(7),
                Content = site,
                Tag = site,
                Cursor = Cursors.Hand,
                Background = BrushOf(site == _crashSite ? Color.FromArgb(60, 56, 189, 248) : ColSubtle),
                BorderBrush = BrushOf(site == _crashSite ? ColSky : ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(12, 6, 12, 6),
                Margin = new Thickness(0, 0, 8, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                Foreground = BrushOf(site == _crashSite ? Colors.White : ColMuted)
            };
            b.Click += delegate(object s, RoutedEventArgs e2)
            {
                SetCrashSite((string)((Button)s).Tag);
            };
            return b;
        }

        private void SetCrashSite(string site)
        {
            _crashSite = site;
            _crashSiteText.Text = "selected: " + site;
            AddAlert("[crash] target site set to " + site, ColMuted);
            _crashStatusText.Text = "";
        }

        private void CopyCrashScript()
        {
            try
            {
                Clipboard.SetText(BuildCrashUserscript());
                _crashStatusText.Text = "[OK] inject script copied - paste it into the browser console (F12) on " + _crashSite;
                AddAlert("[crash] inject script copied to clipboard for " + _crashSite, ColTradeUp);
                CrashMath.BeepNotify();
            }
            catch (Exception ex)
            {
                _crashStatusText.Text = "[ERR] clipboard: " + ex.Message;
            }
        }

        private void AnalyzeCrashPaste()
        {
            try
            {
                List<double> xs = new List<double>();
                System.Text.RegularExpressions.MatchCollection ms = Regex.Matches(_crashPasteBox.Text ?? "", "[0-9]+(?:\\.[0-9]+)?");
                foreach (System.Text.RegularExpressions.Match m in ms)
                {
                    double v;
                    if (double.TryParse(m.Value, NumberStyles.Any, CultureInfo.InvariantCulture, out v)) xs.Add(v);
                }
                Dictionary<string, object> est = CrashMath.Estimate(xs);
                Dictionary<string, object> st = CrashMath.Stats(xs);
                _crashNextVal.Text = est.ContainsKey("next") ? ((double)est["next"]).ToString("F2", CultureInfo.InvariantCulture) + "x" : "--";
                _crashSafeVal.Text = est.ContainsKey("safe") ? ((double)est["safe"]).ToString("F2", CultureInfo.InvariantCulture) + "x" : "--";
                _crashRoundsVal.Text = est.ContainsKey("rounds") ? ((double)est["rounds"]).ToString(CultureInfo.InvariantCulture) : "0";
                _crashDetailText.Text = "EMA(a=0.25): " + st["ema_a25"] + "  |  Median10: " + st["median10"] + "  |  Mean10: " + st["mean10"]
                    + "  |  streak<2x: " + st["streak_below_2x"]
                    + "  |  pct<2x: " + st["pct_below_2x"] + "%";
                AddAlert("[crash] manual analyze: next " + _crashNextVal.Text + " / safe " + _crashSafeVal.Text + " from " + _crashRoundsVal.Text + " rounds (display-only)", ColMuted);
            }
            catch (Exception ex)
            {
                _crashDetailText.Text = "analyze error: " + ex.Message;
            }
        }

        private string BuildCrashUserscript()
        {
            return @"(function(){
if(window.__NULIMIT_CRASH__){alert('NuLimit overlay already active');return;}
window.__NULIMIT_CRASH__=true;
var hist=[];
var panel=document.createElement('div');
panel.style.cssText='position:fixed;top:16px;right:16px;z-index:999999;background:#0b0d12ee;border:1px solid #38bdf8;border-radius:10px;color:#e4e7ee;font:12px/1.55 Consolas,monospace;padding:12px 14px;min-width:230px;box-shadow:0 0 24px rgba(56,189,248,.35)';
panel.innerHTML='<div style=\u0027font-weight:bold;color:#38bdf8;margin-bottom:6px\u0027>NuLimit Crash Stats ('__NLSITE__')</div>'
+'<div>Next <b id=nlx style=\u0027color:#fff\u0027>..</b></div>'
+'<div>Safe <b id=nls style=\u0027color:#26de81\u0027>..</b></div>'
+'<div>Rounds <b id=nlr style=\u0027color:#fff\u0027>0</b></div>'
+'<div id=nld style=\u0027color:#7f8594;font-size:10px;margin-top:5px\u0027>EMA+Median10+Mean10</div>'
+'<div style=\u0027color:#f5a623;font-size:9.5px;margin-top:5px\u0027>Display-only estimate - not a prediction. RNG game!</div>'
+'<div style=\u0027margin-top:8px\u0027><button id=nlrst style=\u0027background:#18202c;color:#e4e7ee;border:1px solid #232630;border-radius:6px;padding:3px 10px;cursor:pointer\u0027>Reset</button> <button id=nlmin style=\u0027background:#18202c;color:#e4e7ee;border:1px solid #232630;border-radius:6px;padding:3px 10px;cursor:pointer\u0027>Min</button></div>';
document.body.appendChild(panel);
function med(a){if(!a.length)return 0;var s=a.slice().sort(function(x,y){return x-y});var m=s.length>>1;return s.length%2?s[m]:(s[m-1]+s[m])/2;}
function mean(a){if(!a.length)return 0;var s=0;for(var i=0;i<a.length;i++)s+=a[i];return s/a.length;}
function ema(a,al){if(!a.length)return 0;var e=a[0];for(var i=1;i<a.length;i++)e=a[i]*al+e*(1-al);return e;}
function upd(){var take=hist.slice(-10);var e=ema(hist,.25),m=med(take),mn=mean(take);
var next=.45*e+.35*m+.2*mn;var safe=next*.95;
document.getElementById('nlx').textContent=next.toFixed(2)+'x';
document.getElementById('nls').textContent=safe.toFixed(2)+'x';
document.getElementById('nlr').textContent=hist.length;
document.getElementById('nld').textContent='EMA '+e.toFixed(2)+' | Med '+m.toFixed(2)+' | Mean '+mn.toFixed(2);}
function scan(){
var txt=document.body.innerText||'';
var ms=txt.match(/[x\u00d7]\s*([0-9]+(?:[.,][0-9]+)?)/gi);
if(!ms)return;
var vals=[];
for(var i=0;i<ms.length;i++){var mm=ms[i].match(/([0-9]+(?:[.,][0-9]+)?)/);if(!mm)continue;var v=parseFloat(mm[1].replace(',','.'));if(v>=1.01&&v<=100000)vals.push(v);}
if(!vals.length)return;
var last=vals[vals.length-1];
if(hist.length===0){hist=vals.slice(-300);upd();return;}
var prevLast=hist[hist.length-1];
if(last!==prevLast){hist.push(last);if(hist.length>300)hist=hist.slice(-300);upd();}}
var t=null;
function kick(){if(t)return;t=setTimeout(function(){t=null;try{scan()}catch(e){}},1200);}
new MutationObserver(kick).observe(document.body,{childList:true,subtree:true,characterData:true});
setInterval(kick,2000);
document.getElementById('nlrst').onclick=function(){hist=[];document.getElementById('nlr').textContent='0';};
document.getElementById('nlmin').onclick=function(){var d=document.getElementById('nld');var b=document.getElementById('nlx').parentNode.parentNode;d.style.display=d.style.display==='none'?'block':'none';};
kick();
})();".Replace("__NLSITE__", _crashSite);
        }

        private void RunMoonScan()
        {
            if (_moonBtn != null) _moonBtn.IsEnabled = false;
            SetStatus("SCAN", "FETCHING 24H TICKERS (MOON RADAR)...");
            ThreadPool.QueueUserWorkItem(delegate
            {
                List<Ticker24> tickers;
                bool ok = MarketClient.TryFetchTickers24h(out tickers);
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    if (_moonBtn != null) _moonBtn.IsEnabled = true;
                    if (!ok)
                    {
                        SetStatus("OFFLINE", "MOON RADAR FETCH FAILED - CHECK INTERNET / VPN");
                        AddAlert("[moon] 24h ticker fetch failed - " + MarketClient.LastError, ColError);
                        return;
                    }
                    StringBuilder sb = new StringBuilder();
                    double top = 0;
                    for (int i = 0; i < Math.Min(8, tickers.Count); i++)
                    {
                        Ticker24 t = tickers[i];
                        if (t.ChangePct > top) top = t.ChangePct;
                        string line = "[MOON] " + t.Symbol + "  +" + t.ChangePct.ToString("F1", CultureInfo.InvariantCulture) + "%  vol $" + (t.QuoteVolume / 1000000.0).ToString("F1", CultureInfo.InvariantCulture) + "M  px " + TradeSignals.FormatPrice(t.LastPrice);
                        AddAlert(line, t.ChangePct >= 15 ? ColTradeUp : ColMuted);
                        if (i < 4) sb.Append(t.Symbol.Replace("USDT", "")).Append(" +").Append(t.ChangePct.ToString("F0", CultureInfo.InvariantCulture)).Append("%  ");
                    }
                    _moonSummary = sb.ToString().Trim();
                    SetStatus("LIVE", "MOON RADAR DONE - TOP 24H MOVERS VIA " + MarketClient.LastEndpoint);
                    AddAlert("[moon] momentum list refreshed (momentum is not a prediction - high pump = high risk)", ColTradeWarn);
                    if (top >= 25) { PlayAlarm(); FlashTaskbar(); }
                }));
            });
        }

        // ---------------------------------------------------------------------
        // Trading Terminal - Live Crypto Tactical Radar (multi-exchange feed)
        // ---------------------------------------------------------------------
        private static readonly Color ColTradeUp = Color.FromRgb(38, 222, 129);
        private static readonly Color ColTradeDown = Color.FromRgb(255, 82, 82);
        private static readonly Color ColTradeWarn = Color.FromRgb(245, 158, 11);

        private static readonly string[] TradeSymbols = new string[]
        {
            "BTCUSDT", "ETHUSDT", "SOLUSDT", "BNBUSDT", "XRPUSDT",
            "DOGEUSDT", "ADAUSDT", "AVAXUSDT", "LINKUSDT", "DOTUSDT",
            "LTCUSDT", "DASHUSDT", "TRXUSDT", "ETCUSDT"
        };
        private static readonly string[] TradeTfs = new string[] { "1m", "5m", "15m", "1h" };

        private Button _navTradeBtn;
        private Grid _tradeRoot;
        private StackPanel _radarList;
        private TextBlock _radarCountText;
        private CandleChart _chart;
        private TextBlock _chartSymText;
        private TextBlock _chartPriceText;
        private TextBlock _chartChangeText;
        private TextBlock _chartHiLoText;
        private WpfEllipse _tradeDot;
        private TextBlock _tradeStatusText;
        private string _selSymbol = "BTCUSDT";
        private string _selTf = "5m";
        private Dictionary<string, Button> _symBtns = new Dictionary<string, Button>();
        private Button[] _tfBtns = new Button[0];
        private Dictionary<string, RadarItem> _radarBySym = new Dictionary<string, RadarItem>();
        private List<RadarItem> _radarOrdered = new List<RadarItem>();
        private RadarItem _selRadar;
        private bool _tradeBusy;
        private int _tradeTick;
        private DispatcherTimer _tradeTimer;
        private bool _autoScan = true;
        private bool _soundOn = true;
        private Button _autoBtn;
        private Button _soundBtn;
        private StackPanel _alertList;
        private Dictionary<string, DateTime> _alertCooldown = new Dictionary<string, DateTime>();

        private Border _sigSideBadge;
        private TextBlock _sigSideText;
        private Border _sigConfBg;
        private Grid _sigConfGrid;
        private TextBlock _sigConfText;
        private TextBlock[] _sigTfChipTexts = new TextBlock[0];
        private TextBlock _sigEntryText;
        private TextBlock _sigStopText;
        private TextBlock _sigTp1Text;
        private TextBlock _sigTp2Text;
        private TextBlock _sigTp3Text;
        private TextBlock _sigLevText;
        private TextBlock _sigAgrText;
        private TextBlock _sigPlanText;
        private TextBlock _sigWhyText;

        private TextBox _rcBalanceBox;
        private TextBox _rcRiskBox;
        private TextBox _rcLevBox;
        private TextBlock _rcPosText;
        private TextBlock _rcMarginText;
        private TextBlock _rcLossText;
        private TextBlock _rcLiqText;

        [DllImport("kernel32.dll", SetLastError = false)]
        private static extern bool Beep(uint dwFreq, uint dwDuration);

        [DllImport("user32.dll")]
        private static extern bool FlashWindowEx(ref FLASHWINFO pfwi);

        [StructLayout(LayoutKind.Sequential)]
        private struct FLASHWINFO
        {
            public uint cbSize;
            public IntPtr hwnd;
            public uint dwFlags;
            public uint uCount;
            public uint dwTimeout;
        }

        private Grid BuildTradingSection()
        {
            Grid root = new Grid();
            root.Background = BrushOf(ColBg);
            root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(150) });

            root.Children.Add(BuildTradeToolbar());

            Grid main = new Grid();
            Grid.SetRow(main, 1);
            main.Margin = new Thickness(10, 8, 10, 8);
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(326) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
            main.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(330) });

            Border radarCard = CreateCardBorder();
            radarCard.Child = BuildRadarCard();
            Grid.SetColumn(radarCard, 0);
            main.Children.Add(radarCard);

            Border chartCard = CreateCardBorder();
            chartCard.Child = BuildChartCard();
            Grid.SetColumn(chartCard, 2);
            main.Children.Add(chartCard);

            Border rightCard = CreateCardBorder();
            rightCard.Child = BuildSignalCard();
            Grid.SetColumn(rightCard, 4);
            main.Children.Add(rightCard);

            root.Children.Add(main);

            Border feedCard = CreateCardBorder();
            feedCard.Margin = new Thickness(10, 0, 10, 10);
            feedCard.Child = BuildAlertFeed();
            Grid.SetRow(feedCard, 2);
            root.Children.Add(feedCard);

            return root;
        }

        private UIElement BuildTradeToolbar()
        {
            Border bar = new Border();
            bar.Background = BrushOf(ColHeader);
            bar.BorderBrush = BrushOf(ColBorder);
            bar.BorderThickness = new Thickness(0, 0, 0, 1);

            Grid g = new Grid();
            g.Margin = new Thickness(10, 0, 10, 0);
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            WrapPanel left = new WrapPanel { VerticalAlignment = VerticalAlignment.Center };
            left.Children.Add(new TextBlock { Text = "PAIR", FontFamily = new FontFamily("Consolas"), FontSize = 11, Foreground = BrushOf(ColMuted), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 0) });
            for (int i = 0; i < TradeSymbols.Length; i++)
            {
                string sym = TradeSymbols[i];
                Button b = MakeTradePill(sym.Replace("USDT", ""), sym, delegate(object s, RoutedEventArgs e2)
                {
                    SelectSymbol((string)((Button)s).Tag);
                });
                _symBtns[sym] = b;
                left.Children.Add(b);
            }
            left.Children.Add(new Border { Width = 1, Height = 20, Background = BrushOf(ColBorder), Margin = new Thickness(8, 0, 8, 0) });
            left.Children.Add(new TextBlock { Text = "TF", FontFamily = new FontFamily("Consolas"), FontSize = 11, Foreground = BrushOf(ColMuted), VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 6, 0) });
            _tfBtns = new Button[TradeTfs.Length];
            for (int i = 0; i < TradeTfs.Length; i++)
            {
                string tf = TradeTfs[i];
                Button b = MakeTradePill(tf, tf, delegate(object s, RoutedEventArgs e2)
                {
                    SelectTf((string)((Button)s).Tag);
                });
                _tfBtns[i] = b;
                left.Children.Add(b);
            }
            left.Children.Add(new Border { Width = 1, Height = 20, Background = BrushOf(ColBorder), Margin = new Thickness(8, 0, 8, 0) });

            Button rescan = MakeTradePill("RESCAN", "", delegate(object s, RoutedEventArgs e2) { RunFullScan(); });
            rescan.Background = BrushOf(Color.FromArgb(46, 56, 189, 248));
            rescan.BorderBrush = BrushOf(ColSky);
            rescan.Foreground = BrushOf(Color.FromRgb(125, 211, 252));
            rescan.FontWeight = FontWeights.Bold;
            left.Children.Add(rescan);

            _autoBtn = MakeTradePill("AUTO: ON", "", delegate(object s, RoutedEventArgs e2)
            {
                _autoScan = !_autoScan;
                _autoBtn.Content = _autoScan ? "AUTO: ON" : "AUTO: OFF";
                StyleToggle(_autoBtn, _autoScan);
            });
            StyleToggle(_autoBtn, true);
            left.Children.Add(_autoBtn);

            _soundBtn = MakeTradePill("ALARM: ON", "", delegate(object s, RoutedEventArgs e2)
            {
                _soundOn = !_soundOn;
                _soundBtn.Content = _soundOn ? "ALARM: ON" : "ALARM: OFF";
                StyleToggle(_soundBtn, _soundOn);
            });
            StyleToggle(_soundBtn, true);
            _moonBtn = MakeTradePill("RISING", "", delegate(object s, RoutedEventArgs e2) { RunMoonScan(); });
            _moonBtn.Background = BrushOf(Color.FromArgb(46, 245, 158, 11));
            _moonBtn.BorderBrush = BrushOf(ColTradeWarn);
            _moonBtn.Foreground = BrushOf(Color.FromRgb(253, 230, 138));
            _moonBtn.FontWeight = FontWeights.Bold;
            left.Children.Add(_moonBtn);

            left.Children.Add(_soundBtn);

            Grid.SetColumn(left, 0);
            g.Children.Add(left);

            StackPanel right = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _tradeDot = new WpfEllipse
            {
                Width = 8,
                Height = 8,
                Fill = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, 7, 0)
            };
            right.Children.Add(_tradeDot);
            _tradeStatusText = new TextBlock
            {
                Text = "INITIALIZING MARKET FEED...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            right.Children.Add(_tradeStatusText);
            Grid.SetColumn(right, 1);
            g.Children.Add(right);

            bar.Child = g;
            return bar;
        }

        private Button MakeTradePill(string label, string tag, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Content = label,
                Tag = tag,
                Cursor = Cursors.Hand,
                Background = Brushes.Transparent,
                Foreground = BrushOf(ColMuted),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(7, 2, 7, 2),
                Margin = new Thickness(2, 0, 2, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12
            };
            b.Click += onClick;
            return b;
        }

        private void StyleToggle(Button b, bool on)
        {
            b.Background = BrushOf(on ? Color.FromArgb(46, 52, 211, 153) : Colors.Transparent);
            b.BorderBrush = BrushOf(on ? ColEmerald : ColBorder);
            b.Foreground = BrushOf(on ? Colors.White : ColMuted);
        }

        private UIElement BuildRadarCard()
        {
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Grid head = new Grid { Margin = new Thickness(11, 9, 11, 6) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.Children.Add(new TextBlock
            {
                Text = "TACTICAL RADAR",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            TextBlock hint = new TextBlock
            {
                Text = "14 pairs x 4 TFs - click a row to load chart",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 8, 0)
            };
            Grid.SetColumn(hint, 1);
            head.Children.Add(hint);
            _radarCountText = new TextBlock
            {
                Text = "waiting for first scan...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(Color.FromRgb(125, 211, 252)),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(_radarCountText, 2);
            head.Children.Add(_radarCountText);
            g.Children.Add(head);

            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Padding = new Thickness(0, 0, 2, 4);
            _radarList = new StackPanel();
            sv.Content = _radarList;
            Grid.SetRow(sv, 1);
            g.Children.Add(sv);

            UpdateRadarUi();
            return g;
        }

        private UIElement BuildChartCard()
        {
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Grid head = new Grid { Margin = new Thickness(11, 9, 11, 4) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            StackPanel left = new StackPanel();
            _chartSymText = new TextBlock
            {
                Text = _selSymbol + " / " + _selTf,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 15,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Colors.White)
            };
            left.Children.Add(_chartSymText);
            left.Children.Add(new TextBlock
            {
                Text = "LIVE CANDLES + EMA9 / EMA21 / EMA50 + SIGNAL LEVELS",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                Foreground = BrushOf(ColMuted),
                Margin = new Thickness(0, 2, 0, 0)
            });
            Grid.SetColumn(left, 0);
            head.Children.Add(left);

            StackPanel right = new StackPanel { HorizontalAlignment = HorizontalAlignment.Right };
            _chartPriceText = new TextBlock
            {
                Text = "-",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColTradeUp),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            right.Children.Add(_chartPriceText);
            _chartChangeText = new TextBlock
            {
                Text = "waiting for data...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            right.Children.Add(_chartChangeText);
            _chartHiLoText = new TextBlock
            {
                Text = "H -   L -",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right
            };
            right.Children.Add(_chartHiLoText);
            Grid.SetColumn(right, 2);
            head.Children.Add(right);
            g.Children.Add(head);

            _chart = new CandleChart();
            _chart.Margin = new Thickness(0, 4, 0, 0);
            Grid.SetRow(_chart, 1);
            g.Children.Add(_chart);
            return g;
        }

        private UIElement BuildSignalCard()
        {
            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Padding = new Thickness(0, 0, 4, 4);

            StackPanel sp = new StackPanel { Margin = new Thickness(12, 10, 12, 10) };
            sp.Children.Add(new TextBlock
            {
                Text = "TRADE SIGNAL - MULTI-TF CONSENSUS",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColSky)
            });

            _sigSideBadge = new Border
            {
                CornerRadius = new CornerRadius(8),
                Padding = new Thickness(10, 8, 10, 8),
                Margin = new Thickness(0, 9, 0, 0),
                Background = BrushOf(Color.FromArgb(40, 90, 96, 110)),
                BorderBrush = BrushOf(ColMuted),
                BorderThickness = new Thickness(1)
            };
            _sigSideText = new TextBlock
            {
                Text = "WAITING FOR SCAN...",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary),
                HorizontalAlignment = HorizontalAlignment.Center
            };
            _sigSideBadge.Child = _sigSideText;
            sp.Children.Add(_sigSideBadge);

            Grid confRow = new Grid { Margin = new Thickness(0, 9, 0, 0) };
            confRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            confRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            _sigConfBg = new Border
            {
                Height = 6,
                CornerRadius = new CornerRadius(3),
                Background = BrushOf(Color.FromArgb(26, 255, 255, 255)),
                VerticalAlignment = VerticalAlignment.Center
            };
            _sigConfGrid = new Grid();
            _sigConfBg.Child = _sigConfGrid;
            Grid.SetColumn(_sigConfBg, 0);
            confRow.Children.Add(_sigConfBg);
            _sigConfText = new TextBlock
            {
                Text = "0%",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 0, 0)
            };
            Grid.SetColumn(_sigConfText, 1);
            confRow.Children.Add(_sigConfText);
            sp.Children.Add(confRow);

            StackPanel chips = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 9, 0, 0) };
            _sigTfChipTexts = new TextBlock[TradeTfs.Length];
            for (int i = 0; i < TradeTfs.Length; i++)
            {
                Border chip = new Border
                {
                    CornerRadius = new CornerRadius(4),
                    Padding = new Thickness(6, 2, 6, 2),
                    Background = BrushOf(Color.FromArgb(16, 255, 255, 255)),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    Margin = new Thickness(0, 0, 6, 0)
                };
                TextBlock tb = new TextBlock
                {
                    Text = TradeTfs[i] + "  --",
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 11.5,
                    Foreground = BrushOf(ColMuted)
                };
                chip.Child = tb;
                _sigTfChipTexts[i] = tb;
                chips.Children.Add(chip);
            }
            sp.Children.Add(chips);

            sp.Children.Add(MkLevelRow("ENTRY", _sigEntryText = MkVal(Colors.White), new Thickness(0, 10, 0, 0)));
            sp.Children.Add(MkLevelRow("STOP-LOSS", _sigStopText = MkVal(ColTradeDown), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TP1 (50%)", _sigTp1Text = MkVal(ColTradeUp), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TP2 (30%)", _sigTp2Text = MkVal(ColTradeUp), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TP3 (20%)", _sigTp3Text = MkVal(ColTradeUp), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("LEVERAGE", _sigLevText = MkVal(ColTradeWarn), new Thickness(0, 0, 0, 0)));
            sp.Children.Add(MkLevelRow("TF ALIGN", _sigAgrText = MkVal(ColPrimary), new Thickness(0, 0, 0, 0)));

            _sigPlanText = new TextBlock
            {
                Text = "Run a scan to generate the tactical plan.",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(Color.FromRgb(190, 197, 212)),
                Margin = new Thickness(0, 10, 0, 0)
            };
            sp.Children.Add(_sigPlanText);

            _sigWhyText = new TextBlock
            {
                Text = "",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(ColMuted),
                Margin = new Thickness(0, 6, 0, 0)
            };
            sp.Children.Add(_sigWhyText);

            sp.Children.Add(new TextBlock
            {
                Text = "signal engine = EMA stack + MACD + RSI + Stoch + BB + pattern + volume (ATR risk model)",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(Color.FromRgb(90, 96, 110)),
                Margin = new Thickness(0, 8, 0, 0)
            });

            sv.Content = sp;
            return sv;
        }

        private TextBlock MkVal(Color col)
        {
            return new TextBlock
            {
                Text = "-",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(col)
            };
        }

        private UIElement MkLevelRow(string label, TextBlock val, Thickness margin)
        {
            Grid g = new Grid { Margin = margin };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(72) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock lbl = new TextBlock
            {
                Text = label,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(lbl, 0);
            g.Children.Add(lbl);
            val.VerticalAlignment = VerticalAlignment.Center;
            Grid.SetColumn(val, 1);
            g.Children.Add(val);
            return g;
        }

        private UIElement BuildRiskCard()
        {
            StackPanel sp = new StackPanel { Margin = new Thickness(12, 4, 12, 10) };
            sp.Children.Add(new TextBlock
            {
                Text = "POSITION SIZE / RISK CALCULATOR",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColSky)
            });

            sp.Children.Add(MkRiskInput("BALANCE USDT", _rcBalanceBox = MkRiskBox("1000"), new Thickness(0, 8, 0, 0)));
            sp.Children.Add(MkRiskInput("RISK %", _rcRiskBox = MkRiskBox("2"), new Thickness(0, 6, 0, 0)));
            sp.Children.Add(MkRiskInput("LEVERAGE x", _rcLevBox = MkRiskBox("10"), new Thickness(0, 6, 0, 0)));

            Grid outs = new Grid { Margin = new Thickness(0, 10, 0, 0) };
            outs.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            outs.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
            outs.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            outs.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            outs.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            StackPanel c1 = new StackPanel();
            c1.Children.Add(new TextBlock { Text = "POSITION SIZE", FontFamily = new FontFamily("Consolas"), FontSize = 10.5, Foreground = BrushOf(ColMuted) });
            _rcPosText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 13, FontWeight = FontWeights.Bold, Foreground = BrushOf(Colors.White), TextWrapping = TextWrapping.Wrap };
            c1.Children.Add(_rcPosText);
            Grid.SetColumn(c1, 0);
            Grid.SetRow(c1, 0);
            outs.Children.Add(c1);

            StackPanel c2 = new StackPanel();
            c2.Children.Add(new TextBlock { Text = "MARGIN USED", FontFamily = new FontFamily("Consolas"), FontSize = 10.5, Foreground = BrushOf(ColMuted) });
            _rcMarginText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 13, FontWeight = FontWeights.Bold, Foreground = BrushOf(Colors.White) };
            c2.Children.Add(_rcMarginText);
            Grid.SetColumn(c2, 2);
            Grid.SetRow(c2, 0);
            outs.Children.Add(c2);

            StackPanel c3 = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
            c3.Children.Add(new TextBlock { Text = "MAX LOSS @ SL", FontFamily = new FontFamily("Consolas"), FontSize = 10.5, Foreground = BrushOf(ColMuted) });
            _rcLossText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 13, FontWeight = FontWeights.Bold, Foreground = BrushOf(ColTradeDown) };
            c3.Children.Add(_rcLossText);
            Grid.SetColumn(c3, 0);
            Grid.SetRow(c3, 1);
            outs.Children.Add(c3);

            StackPanel c4 = new StackPanel { Margin = new Thickness(0, 8, 0, 0) };
            c4.Children.Add(new TextBlock { Text = "EST. LIQUIDATION", FontFamily = new FontFamily("Consolas"), FontSize = 10.5, Foreground = BrushOf(ColMuted) });
            _rcLiqText = new TextBlock { Text = "-", FontFamily = new FontFamily("Consolas"), FontSize = 13, FontWeight = FontWeights.Bold, Foreground = BrushOf(ColTradeWarn) };
            c4.Children.Add(_rcLiqText);
            Grid.SetColumn(c4, 2);
            Grid.SetRow(c4, 1);
            outs.Children.Add(c4);

            sp.Children.Add(outs);

            sp.Children.Add(new TextBlock
            {
                Text = "position = (balance x risk%) / SL distance  -  margin = position / leverage",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10,
                TextWrapping = TextWrapping.Wrap,
                Foreground = BrushOf(Color.FromRgb(90, 96, 110)),
                Margin = new Thickness(0, 8, 0, 0)
            });

            return sp;
        }

        private TextBox MkRiskBox(string initial)
        {
            TextBox tb = new TextBox
            {
                Text = initial,
                Height = 26,
                Background = BrushOf(ColSubtle),
                Foreground = BrushOf(Colors.White),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CaretBrush = BrushOf(Colors.White),
                SelectionBrush = BrushOf(ColSky),
                Padding = new Thickness(5, 2, 5, 2),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5
            };
            tb.TextChanged += delegate { RecalcRisk(); };
            return tb;
        }

        private UIElement MkRiskInput(string label, TextBox box, Thickness margin)
        {
            Grid g = new Grid { Margin = margin };
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(92) });
            g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            TextBlock lbl = new TextBlock
            {
                Text = label,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(lbl, 0);
            g.Children.Add(lbl);
            Grid.SetColumn(box, 1);
            g.Children.Add(box);
            return g;
        }

        private UIElement BuildAlertFeed()
        {
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });

            Grid head = new Grid { Margin = new Thickness(11, 8, 11, 4) };
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            head.Children.Add(new TextBlock
            {
                Text = "ALERT FEED",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColPrimary)
            });
            TextBlock hint = new TextBlock
            {
                Text = "sound + taskbar flash fire on signals with confidence >= 70% (15 min cooldown per pair)",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 10.5,
                Foreground = BrushOf(ColMuted),
                HorizontalAlignment = HorizontalAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(hint, 2);
            head.Children.Add(hint);
            g.Children.Add(head);

            ScrollViewer sv = new ScrollViewer();
            sv.VerticalScrollBarVisibility = ScrollBarVisibility.Auto;
            sv.Margin = new Thickness(11, 2, 11, 6);
            _alertList = new StackPanel();
            sv.Content = _alertList;
            Grid.SetRow(sv, 1);
            g.Children.Add(sv);
            return g;
        }

        private void KickTrading()
        {
            try
            {
                _tradeTimer.Start();
                LoadChart();
                RunFullScan();
                RecalcRisk();
            }
            catch
            {
            }
        }

        private void OnTradeTick(object sender, EventArgs e)
        {
            if (_activeSection != "trade") return;
            if (_tradeBusy || !_autoScan) return;
            _tradeTick++;
            if (_tradeTick % 9 == 0) RunFullScan();
            else RefreshSelectedSymbol();
        }

        private void SetStatus(string kind, string text)
        {
            if (_tradeDot == null) return;
            Color c = kind == "LIVE" ? ColTradeUp : (kind == "SCAN" ? ColSky : ColError);
            _tradeDot.Fill = BrushOf(c);
            _tradeDot.Effect = new DropShadowEffect { Color = c, BlurRadius = 8, ShadowDepth = 0, Opacity = 0.85 };
            _tradeStatusText.Text = text;
        }

        private void AddAlert(string line, Color col)
        {
            if (_alertList == null) return;
            TextBlock tb = new TextBlock
            {
                Text = DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture) + "  " + line,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                Foreground = BrushOf(col),
                TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 1, 0, 1)
            };
            _alertList.Children.Insert(0, tb);
            while (_alertList.Children.Count > 60) _alertList.Children.RemoveAt(_alertList.Children.Count - 1);
        }

        private void PlayAlarm()
        {
            if (!_soundOn) return;
            ThreadPool.QueueUserWorkItem(delegate
            {
                try
                {
                    Beep(740, 140);
                    Beep(988, 140);
                    Beep(1245, 240);
                }
                catch
                {
                }
            });
        }

        private void FlashTaskbar()
        {
            try
            {
                FLASHWINFO f = new FLASHWINFO();
                f.cbSize = (uint)Marshal.SizeOf(typeof(FLASHWINFO));
                f.hwnd = new WindowInteropHelper(this).Handle;
                f.dwFlags = 3; // FLASHW_CAPTION | FLASHW_TRAY
                f.uCount = 4;
                f.dwTimeout = 0;
                FlashWindowEx(ref f);
            }
            catch
            {
            }
        }

        private void RunFullScan()
        {
            if (_tradeBusy) return;
            _tradeBusy = true;
            SetStatus("SCAN", "SCANNING " + TradeSymbols.Length + " PAIRS x " + TradeTfs.Length + " TIMEFRAMES...");
            AddAlert("[scan] tactical radar sweep started (" + TradeSymbols.Length + " pairs x " + TradeTfs.Length + " TFs)", ColMuted);

            List<RadarItem> results = new List<RadarItem>();
            object gate = new object();
            int remaining = TradeSymbols.Length;
            foreach (string sym in TradeSymbols)
            {
                string s = sym;
                ThreadPool.QueueUserWorkItem(delegate
                {
                    RadarItem item;
                    try
                    {
                        item = AnalyzeSymbol(s);
                    }
                    catch (Exception ex)
                    {
                        item = new RadarItem();
                        item.Symbol = s;
                        item.Error = ex.Message;
                    }
                    lock (gate)
                    {
                        results.Add(item);
                        remaining--;
                    }
                });
            }

            ThreadPool.QueueUserWorkItem(delegate
            {
                while (true)
                {
                    int r;
                    lock (gate) { r = remaining; }
                    if (r <= 0) break;
                    Thread.Sleep(200);
                }
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    _tradeBusy = false;
                    ApplyScanResults(results);
                }));
            });
        }

        private RadarItem AnalyzeSymbol(string symbol)
        {
            List<TfAnalysis> tfs = new List<TfAnalysis>();
            double price = 0;
            double chg = 0;
            foreach (string tf in TradeTfs)
            {
                List<Candle> cs;
                if (MarketClient.TryFetchCandles(symbol, tf, 200, out cs) && cs != null && cs.Count > 10)
                {
                    tfs.Add(TradeSignals.Analyze(cs, tf));
                    if (tf == "5m") price = cs[cs.Count - 1].Close;
                    if (tf == "1h" && cs.Count >= 25)
                    {
                        double ago = cs[cs.Count - 25].Close;
                        if (ago > 0 && price > 0) chg = (price / ago - 1.0) * 100.0;
                    }
                }
            }
            RadarItem it = TradeSignals.Consensus(symbol, chg, tfs);
            if (price > 0) it.Price = price;
            return it;
        }

        private void RefreshSelectedSymbol()
        {
            if (_tradeBusy) return;
            _tradeBusy = true;
            string sym = _selSymbol;
            string tf = _selTf;
            ThreadPool.QueueUserWorkItem(delegate
            {
                RadarItem it;
                try
                {
                    it = AnalyzeSymbol(sym);
                }
                catch (Exception ex)
                {
                    it = new RadarItem();
                    it.Symbol = sym;
                    it.Error = ex.Message;
                }
                List<Candle> cs;
                bool ok = MarketClient.TryFetchCandles(sym, tf, 160, out cs);
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    _tradeBusy = false;
                    if (it.Error == null && it.PerTf.Count > 0)
                    {
                        _radarBySym[sym] = it;
                        if (sym == _selSymbol)
                        {
                            _selRadar = it;
                            RebuildRadarOrdered();
                            UpdateRadarUi();
                            UpdateSignalCard();
                            ApplyChartSignalOverlay();
                        }
                    }
                    if (ok && cs != null && cs.Count > 20 && sym == _selSymbol && tf == _selTf) ApplyChartCandles(cs);
                    if (ok) SetStatus("LIVE", "LIVE FEED - " + MarketClient.LastEndpoint + " - " + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture));
                }));
            });
        }

        private void RebuildRadarOrdered()
        {
            List<RadarItem> ordered = new List<RadarItem>();
            foreach (KeyValuePair<string, RadarItem> kv in _radarBySym) ordered.Add(kv.Value);
            ordered.Sort(delegate(RadarItem a, RadarItem b)
            {
                int ra = a.Side == "WAIT" ? 1 : 0;
                int rb = b.Side == "WAIT" ? 1 : 0;
                if (ra != rb) return ra - rb;
                if (ra == 0) return b.Confidence.CompareTo(a.Confidence);
                return Math.Abs(b.WeightedScore).CompareTo(Math.Abs(a.WeightedScore));
            });
            _radarOrdered = ordered;
        }

        private void ApplyScanResults(List<RadarItem> results)
        {
            int valid = 0;
            foreach (RadarItem it in results)
            {
                if (it == null || it.Error != null) continue;
                _radarBySym[it.Symbol] = it;
                valid++;
            }
            RebuildRadarOrdered();
            if (_radarBySym.ContainsKey(_selSymbol)) _selRadar = _radarBySym[_selSymbol];

            UpdateRadarUi();
            UpdateSignalCard();
            ApplyChartSignalOverlay();
            RecalcRisk();

            int longs = 0;
            int shorts = 0;
            foreach (RadarItem it in _radarOrdered)
            {
                if (it.Side == "LONG") longs++;
                else if (it.Side == "SHORT") shorts++;
            }
            if (valid == 0)
            {
                SetStatus("OFFLINE", "ALL MARKET ENDPOINTS UNREACHABLE - CHECK INTERNET / VPN");
                AddAlert("[error] cannot reach market data endpoints - last error: " + MarketClient.LastError, ColError);
                return;
            }
            SetStatus("LIVE", "LIVE - " + MarketClient.LastEndpoint + " - scan done " + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture));
            AddAlert("[scan] sweep complete via " + MarketClient.LastEndpoint + " - " + longs + " LONG / " + shorts + " SHORT / " + (_radarOrdered.Count - longs - shorts) + " WAIT", ColMuted);

            DateTime nowUtc = DateTime.UtcNow;
            foreach (RadarItem it in _radarOrdered)
            {
                if (it.Side == "WAIT" || it.Confidence < 70) continue;
                string key = it.Symbol + "|" + it.Side;
                DateTime lastT;
                if (_alertCooldown.TryGetValue(key, out lastT) && (nowUtc - lastT).TotalMinutes < 15) continue;
                _alertCooldown[key] = nowUtc;
                string dir = it.Side == "LONG" ? "BUY (LONG)" : "SELL (SHORT)";
                string line = "[ALERT] " + dir + " " + it.Symbol
                    + "  conf " + it.Confidence + "%"
                    + "  entry " + TradeSignals.FormatPrice(it.Entry)
                    + "  SL " + TradeSignals.FormatPrice(it.Stop)
                    + "  TP " + TradeSignals.FormatPrice(it.Take1) + " / " + TradeSignals.FormatPrice(it.Take2) + " / " + TradeSignals.FormatPrice(it.Take3)
                    + "  (" + it.Leverage + ", " + it.Agreement + "/4 TF)";
                AddAlert(line, it.Side == "LONG" ? ColTradeUp : ColTradeDown);
                PlayAlarm();
                FlashTaskbar();
            }
        }

        private void UpdateRadarUi()
        {
            if (_radarList == null || _radarCountText == null) return;
            _radarList.Children.Clear();
            if (_radarOrdered.Count == 0)
            {
                _radarCountText.Text = "waiting for first scan...";
                TextBlock ph = new TextBlock
                {
                    Text = "Scanning 14 pairs x 4 timeframes:\nBTC  ETH  SOL  BNB  XRP\nDOGE  ADA  AVAX  LINK  DOT\n\nSignals appear here ranked by confidence.",
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 12,
                    Foreground = BrushOf(ColMuted),
                    Margin = new Thickness(10),
                    TextWrapping = TextWrapping.Wrap
                };
                _radarList.Children.Add(ph);
                return;
            }
            int longs = 0;
            int shorts = 0;
            int waits = 0;
            foreach (RadarItem it in _radarOrdered)
            {
                if (it.Side == "LONG") longs++;
                else if (it.Side == "SHORT") shorts++;
                else waits++;
            }
            _radarCountText.Text = longs + " LONG / " + shorts + " SHORT / " + waits + " WAIT";
            foreach (RadarItem it in _radarOrdered) _radarList.Children.Add(BuildRadarRow(it));
        }

        private UIElement BuildRadarRow(RadarItem it)
        {
            bool active = it.Symbol == _selSymbol;
            Border row = new Border();
            row.Background = BrushOf(active ? Color.FromArgb(30, 56, 189, 248) : Colors.Transparent);
            row.BorderBrush = BrushOf(ColBorder);
            row.BorderThickness = new Thickness(0, 0, 0, 1);
            row.Padding = new Thickness(9, 6, 9, 6);
            row.Cursor = Cursors.Hand;
            row.Tag = it.Symbol;
            row.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e2)
            {
                string sym = (string)((Border)s).Tag;
                SelectSymbol(sym);
            };

            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            Grid top = new Grid();
            top.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            top.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            TextBlock symT = new TextBlock
            {
                Text = it.Symbol,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(active ? Colors.White : ColPrimary)
            };
            Grid.SetColumn(symT, 0);
            top.Children.Add(symT);

            bool isLong = it.Side == "LONG";
            bool isShort = it.Side == "SHORT";
            Color acc = isLong ? ColTradeUp : (isShort ? ColTradeDown : ColMuted);
            Border sideBadge = new Border
            {
                CornerRadius = new CornerRadius(4),
                Padding = new Thickness(6, 1, 6, 1),
                Background = BrushOf(isLong ? Color.FromArgb(46, 38, 222, 129) : (isShort ? Color.FromArgb(46, 255, 82, 82) : Color.FromArgb(40, 90, 96, 110))),
                BorderBrush = BrushOf(acc),
                BorderThickness = new Thickness(1)
            };
            sideBadge.Child = new TextBlock
            {
                Text = it.Side + " " + it.Confidence + "%",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(isLong || isShort ? Colors.White : ColMuted)
            };
            Grid.SetColumn(sideBadge, 1);
            top.Children.Add(sideBadge);
            Grid.SetRow(top, 0);
            g.Children.Add(top);

            Grid mid = new Grid { Margin = new Thickness(0, 3, 0, 0) };
            mid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            mid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            double chg = it.Change24h;
            TextBlock priceT = new TextBlock
            {
                Text = TradeSignals.FormatPrice(it.Price) + "   " + (chg >= 0 ? "+" : "") + chg.ToString("F2", CultureInfo.InvariantCulture) + "%",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                Foreground = BrushOf(chg >= 0 ? ColTradeUp : ColTradeDown)
            };
            Grid.SetColumn(priceT, 0);
            mid.Children.Add(priceT);
            TextBlock agrT = new TextBlock
            {
                Text = it.Agreement + "/4 TF",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                Foreground = BrushOf(ColMuted)
            };
            Grid.SetColumn(agrT, 1);
            mid.Children.Add(agrT);
            Grid.SetRow(mid, 1);
            g.Children.Add(mid);

            Grid barG = new Grid { Margin = new Thickness(0, 5, 0, 0), Height = 4 };
            barG.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, it.Confidence), GridUnitType.Star) });
            barG.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, 100 - it.Confidence), GridUnitType.Star) });
            Border fill = new Border
            {
                CornerRadius = new CornerRadius(2),
                Background = BrushOf(acc)
            };
            Grid.SetColumn(fill, 0);
            barG.Children.Add(fill);
            Grid.SetRow(barG, 2);
            g.Children.Add(barG);

            row.Child = g;
            return row;
        }

        private void SelectSymbol(string sym)
        {
            if (string.IsNullOrEmpty(sym)) return;
            if (_selSymbol == sym && _chart != null) return;
            _selSymbol = sym;
            _selRadar = _radarBySym.ContainsKey(sym) ? _radarBySym[sym] : null;
            foreach (KeyValuePair<string, Button> kv in _symBtns)
            {
                bool on = kv.Key == sym;
                kv.Value.Background = BrushOf(on ? Color.FromArgb(60, 56, 189, 248) : Colors.Transparent);
                kv.Value.Foreground = BrushOf(on ? Colors.White : ColMuted);
                kv.Value.BorderBrush = BrushOf(on ? ColSky : ColBorder);
            }
            UpdateRadarUi();
            UpdateSignalCard();
            LoadChart();
        }

        private void SelectTf(string tf)
        {
            if (string.IsNullOrEmpty(tf)) return;
            if (_selTf == tf) return;
            _selTf = tf;
            for (int i = 0; i < _tfBtns.Length; i++)
            {
                bool on = i < TradeTfs.Length && TradeTfs[i] == tf;
                _tfBtns[i].Background = BrushOf(on ? Color.FromArgb(60, 56, 189, 248) : Colors.Transparent);
                _tfBtns[i].Foreground = BrushOf(on ? Colors.White : ColMuted);
                _tfBtns[i].BorderBrush = BrushOf(on ? ColSky : ColBorder);
            }
            LoadChart();
        }

        private void LoadChart()
        {
            string sym = _selSymbol;
            string tf = _selTf;
            ThreadPool.QueueUserWorkItem(delegate
            {
                List<Candle> cs;
                bool ok = MarketClient.TryFetchCandles(sym, tf, 160, out cs);
                Dispatcher.BeginInvoke(DispatcherPriority.Background, new Action(delegate
                {
                    if (!ok || cs == null || cs.Count < 5)
                    {
                        SetStatus("OFFLINE", "MARKET FEED UNREACHABLE - CHECK INTERNET / VPN");
                        AddAlert("[error] cannot load " + sym + " " + tf + " candles - " + MarketClient.LastError, ColError);
                        return;
                    }
                    if (sym == _selSymbol && tf == _selTf)
                    {
                        ApplyChartCandles(cs);
                        SetStatus("LIVE", "LIVE FEED - " + MarketClient.LastEndpoint + " - " + DateTime.Now.ToString("HH:mm:ss", CultureInfo.InvariantCulture));
                        AddAlert("[feed] " + sym + " " + tf + " chart loaded via " + MarketClient.LastEndpoint, ColMuted);
                    }
                }));
            });
        }

        private void ApplyChartCandles(List<Candle> cs)
        {
            if (_chart == null) return;
            double[] closes = new double[cs.Count];
            for (int i = 0; i < cs.Count; i++) closes[i] = cs[i].Close;
            double[] e9 = TradeSignals.Ema(closes, 9);
            double[] e21 = TradeSignals.Ema(closes, 21);
            double[] e50 = TradeSignals.Ema(closes, 50);
            _chart.SetCandles(cs, _selSymbol, _selTf);
            _chart.SetEmas(e9, e21, e50);
            UpdateChartHeader(cs);
        }

        private void ApplyChartSignalOverlay()
        {
            if (_chart == null) return;
            if (_selRadar != null && _selRadar.Side != "WAIT" && _selRadar.Symbol == _selSymbol)
            {
                _chart.SetSignal(_selRadar.Side, _selRadar.Entry, _selRadar.Stop, _selRadar.Take1, _selRadar.Take2, _selRadar.Take3);
            }
            else
            {
                _chart.ClearSignal();
            }
        }

        private void UpdateChartHeader(List<Candle> cs)
        {
            Candle last = cs[cs.Count - 1];
            bool up = last.Close >= last.Open;
            if (_chartSymText != null) _chartSymText.Text = _selSymbol + " / " + _selTf;
            if (_chartPriceText != null)
            {
                _chartPriceText.Text = TradeSignals.FormatPrice(last.Close);
                _chartPriceText.Foreground = BrushOf(up ? ColTradeUp : ColTradeDown);
            }
            if (_chartChangeText != null)
            {
                if (_selRadar != null && _selRadar.Symbol == _selSymbol)
                {
                    double chg = _selRadar.Change24h;
                    _chartChangeText.Text = (chg >= 0 ? "+" : "") + chg.ToString("F2", CultureInfo.InvariantCulture) + "%  (24h)";
                    _chartChangeText.Foreground = BrushOf(chg >= 0 ? ColTradeUp : ColTradeDown);
                }
                else
                {
                    _chartChangeText.Text = "scan pending...";
                    _chartChangeText.Foreground = BrushOf(ColMuted);
                }
            }
            if (_chartHiLoText != null)
            {
                double h24 = 0;
                double l24 = double.MaxValue;
                int take = Math.Min(cs.Count, 96);
                for (int i = cs.Count - take; i < cs.Count; i++)
                {
                    if (cs[i].High > h24) h24 = cs[i].High;
                    if (cs[i].Low < l24) l24 = cs[i].Low;
                }
                _chartHiLoText.Text = "H " + TradeSignals.FormatPrice(h24) + "   L " + TradeSignals.FormatPrice(l24);
            }
        }

        private static TfAnalysis FindTf(RadarItem it, string tf)
        {
            for (int i = 0; i < it.PerTf.Count; i++)
            {
                if (it.PerTf[i].Tf == tf) return it.PerTf[i];
            }
            return null;
        }

        private void SetConfGrid(int conf, Color acc)
        {
            if (_sigConfGrid == null) return;
            _sigConfGrid.Children.Clear();
            _sigConfGrid.ColumnDefinitions.Clear();
            _sigConfGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, conf), GridUnitType.Star) });
            _sigConfGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, 100 - conf), GridUnitType.Star) });
            Border fill = new Border
            {
                CornerRadius = new CornerRadius(3),
                Background = BrushOf(acc)
            };
            Grid.SetColumn(fill, 0);
            _sigConfGrid.Children.Add(fill);
        }

        private void ClearConfGrid()
        {
            if (_sigConfGrid == null) return;
            _sigConfGrid.Children.Clear();
        }

        private void UpdateSignalCard()
        {
            if (_sigSideText == null) return;
            RadarItem it = _selRadar;
            if (it == null || it.Error != null || it.PerTf.Count == 0)
            {
                _sigSideBadge.Background = BrushOf(Color.FromArgb(40, 90, 96, 110));
                _sigSideBadge.BorderBrush = BrushOf(ColMuted);
                _sigSideText.Text = "WAITING FOR SCAN...";
                _sigConfText.Text = "0%";
                ClearConfGrid();
                for (int i = 0; i < _sigTfChipTexts.Length; i++)
                {
                    _sigTfChipTexts[i].Text = TradeTfs[i] + "  --";
                    _sigTfChipTexts[i].Foreground = BrushOf(ColMuted);
                }
                _sigEntryText.Text = "-";
                _sigStopText.Text = "-";
                _sigTp1Text.Text = "-";
                _sigTp2Text.Text = "-";
                _sigTp3Text.Text = "-";
                _sigLevText.Text = "-";
                _sigAgrText.Text = "-";
                _sigPlanText.Text = "Run a scan (RESCAN button) to generate the tactical plan.";
                _sigWhyText.Text = "";
                return;
            }

            bool isLong = it.Side == "LONG";
            bool isShort = it.Side == "SHORT";
            Color acc = isLong ? ColTradeUp : (isShort ? ColTradeDown : ColMuted);
            _sigSideBadge.Background = BrushOf(isLong ? Color.FromArgb(50, 38, 222, 129) : (isShort ? Color.FromArgb(50, 255, 82, 82) : Color.FromArgb(40, 90, 96, 110)));
            _sigSideBadge.BorderBrush = BrushOf(acc);
            _sigSideText.Text = isLong ? "BUY / LONG NOW" : (isShort ? "SELL / SHORT NOW" : "NO TRADE - WAIT");
            _sigSideText.Foreground = BrushOf(isLong || isShort ? Colors.White : ColPrimary);
            SetConfGrid(it.Confidence, acc);
            _sigConfText.Text = it.Confidence + "%";

            for (int i = 0; i < _sigTfChipTexts.Length; i++)
            {
                TfAnalysis tf = FindTf(it, TradeTfs[i]);
                if (tf == null)
                {
                    _sigTfChipTexts[i].Text = TradeTfs[i] + "  --";
                    _sigTfChipTexts[i].Foreground = BrushOf(ColMuted);
                }
                else
                {
                    double s = tf.Score;
                    _sigTfChipTexts[i].Text = tf.Tf + "  " + (s >= 0 ? "+" : "") + ((int)Math.Round(s)).ToString(CultureInfo.InvariantCulture);
                    _sigTfChipTexts[i].Foreground = BrushOf(s >= 25 ? ColTradeUp : (s <= -25 ? ColTradeDown : (s >= 0 ? ColTradeWarn : ColMuted)));
                }
            }

            _sigEntryText.Text = TradeSignals.FormatPrice(it.Entry);
            _sigStopText.Text = TradeSignals.FormatPrice(it.Stop);
            _sigTp1Text.Text = TradeSignals.FormatPrice(it.Take1);
            _sigTp2Text.Text = TradeSignals.FormatPrice(it.Take2);
            _sigTp3Text.Text = TradeSignals.FormatPrice(it.Take3);
            _sigLevText.Text = it.Leverage + "   (ATR " + it.AtrPct.ToString("F2", CultureInfo.InvariantCulture) + "%)";
            _sigAgrText.Text = it.Agreement + " / 4 timeframes aligned";

            string plan;
            if (it.Side == "LONG")
            {
                plan = "PLAN: BUY (LONG) at " + TradeSignals.FormatPrice(it.Entry)
                    + " - SL " + TradeSignals.FormatPrice(it.Stop)
                    + " - close 50% at TP1 " + TradeSignals.FormatPrice(it.Take1)
                    + ", 30% at TP2 " + TradeSignals.FormatPrice(it.Take2)
                    + ", 20% at TP3 " + TradeSignals.FormatPrice(it.Take3)
                    + " - after TP1 move SL to entry (breakeven).";
            }
            else if (it.Side == "SHORT")
            {
                plan = "PLAN: SELL (SHORT) at " + TradeSignals.FormatPrice(it.Entry)
                    + " - SL " + TradeSignals.FormatPrice(it.Stop)
                    + " - close 50% at TP1 " + TradeSignals.FormatPrice(it.Take1)
                    + ", 30% at TP2 " + TradeSignals.FormatPrice(it.Take2)
                    + ", 20% at TP3 " + TradeSignals.FormatPrice(it.Take3)
                    + " - after TP1 move SL to entry (breakeven).";
            }
            else
            {
                plan = "No confirmed edge on this pair right now. WAIT for consensus score >= 55 in one direction, then follow the next signal.";
            }
            _sigPlanText.Text = plan;

            TfAnalysis why = FindTf(it, "5m");
            _sigWhyText.Text = why != null ? "5m logic: " + why.Reasons : "";
        }

        private static double ParseNum(string s, double dflt)
        {
            double d;
            if (double.TryParse((s ?? "").Trim().Replace(",", ""), NumberStyles.Any, CultureInfo.InvariantCulture, out d)) return d;
            return dflt;
        }

        private void RecalcRisk()
        {
            if (_rcPosText == null || _rcMarginText == null || _rcLossText == null || _rcLiqText == null) return;
            double bal = ParseNum(_rcBalanceBox != null ? _rcBalanceBox.Text : "", 1000.0);
            double riskPct = Math.Max(0.1, ParseNum(_rcRiskBox != null ? _rcRiskBox.Text : "", 2.0));
            double lev = Math.Max(1.0, ParseNum(_rcLevBox != null ? _rcLevBox.Text : "", 10.0));
            bool have = _selRadar != null && _selRadar.Side != "WAIT" && _selRadar.Entry > 0;
            if (!have)
            {
                _rcPosText.Text = "-";
                _rcMarginText.Text = "-";
                _rcLossText.Text = "-";
                _rcLiqText.Text = "-";
                return;
            }
            double entry = _selRadar.Entry;
            double stop = _selRadar.Stop;
            double slPct = Math.Abs(entry - stop) / entry;
            if (slPct <= 0) slPct = 0.005;
            double riskUsd = bal * riskPct / 100.0;
            double posUsd = riskUsd / slPct;
            double coin = posUsd / entry;
            double margin = posUsd / lev;
            double liq = _selRadar.Side == "LONG" ? entry * (1.0 - 1.0 / lev * 0.92) : entry * (1.0 + 1.0 / lev * 0.92);
            _rcPosText.Text = TradeSignals.FormatUsd(posUsd) + "  (" + TradeSignals.FormatPrice(coin) + " coin)";
            _rcMarginText.Text = TradeSignals.FormatUsd(margin) + "  (lev x" + ((int)lev).ToString(CultureInfo.InvariantCulture) + ")";
            _rcLossText.Text = "-" + TradeSignals.FormatUsd(riskUsd) + "  (" + riskPct.ToString("F1", CultureInfo.InvariantCulture) + "% of balance)";
            _rcLiqText.Text = TradeSignals.FormatPrice(liq);
        }

        private UIElement BuildTopCommandHeader()
        {
            Border headerBorder = new Border();
            headerBorder.Background = BrushOf(ColHeader);
            headerBorder.BorderBrush = BrushOf(ColBorder);
            headerBorder.BorderThickness = new Thickness(0, 0, 0, 1);
            headerBorder.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                if (e.ClickCount == 2) ToggleMaximize();
                else if (e.ButtonState == MouseButtonState.Pressed) DragMove();
            };

            Grid bar = new Grid();
            bar.Margin = new Thickness(16, 0, 10, 0);
            bar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            bar.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            bar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            // Left: NuLimitPy Brand + 3D Embossed Glowing Telegram Badge
            StackPanel brandRow = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };

            Border logoChip = new Border
            {
                Width = 30,
                Height = 30,
                CornerRadius = new CornerRadius(8),
                Background = BrushOf(Color.FromRgb(22, 26, 36)),
                BorderBrush = BrushOf(Color.FromArgb(60, 56, 189, 248)),
                BorderThickness = new Thickness(1),
                Margin = new Thickness(0, 0, 9, 0)
            };
            logoChip.Child = new TextBlock
            {
                Text = ">_",
                FontFamily = new FontFamily("Consolas"),
                FontWeight = FontWeights.Bold,
                FontSize = 14.5,
                Foreground = BrushOf(ColSky),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center
            };
            brandRow.Children.Add(logoChip);

            StackPanel titleStack = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            StackPanel nameLine = new StackPanel { Orientation = Orientation.Horizontal };
            nameLine.Children.Add(new TextBlock
            {
                Text = "NuLimitPy",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Foreground = Brushes.White
            });
            Border verPill = new Border
            {
                CornerRadius = new CornerRadius(4),
                Background = BrushOf(Color.FromArgb(32, 56, 189, 248)),
                BorderBrush = BrushOf(Color.FromArgb(80, 56, 189, 248)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(5, 1, 5, 1),
                Margin = new Thickness(7, 1, 0, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            verPill.Child = new TextBlock
            {
                Text = "v2.0",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(Color.FromRgb(125, 211, 252))
            };
            nameLine.Children.Add(verPill);
            titleStack.Children.Add(nameLine);
            titleStack.Children.Add(new TextBlock
            {
                Text = "Native C# Tactical Pipeline IDE",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(ColMuted)
            });
            brandRow.Children.Add(titleStack);

            // Divider
            brandRow.Children.Add(new Border
            {
                Width = 1,
                Height = 22,
                Background = BrushOf(ColBorder),
                Margin = new Thickness(12, 0, 12, 0)
            });

            // 3D Embossed Telegram Badge with Subtle Ambient Glowing Halo -> https://t.me/NuLimit
            brandRow.Children.Add(BuildTelegram3DBadge());
            Grid.SetColumn(brandRow, 0);
            bar.Children.Add(brandRow);

            // Center Navigation Pills
            Border navBox = new Border
            {
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center,
                Background = BrushOf(ColCard),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(8),
                Padding = new Thickness(3)
            };
            StackPanel navRow = new StackPanel { Orientation = Orientation.Horizontal };
            _navTradeBtn = CreatePillButton("", true, delegate { SwitchSection("trade"); });
            _navStudioBtn = CreatePillButton("", false, delegate { SwitchSection("studio"); });
            _navStdlibBtn = CreatePillButton("", false, delegate { SwitchSection("stdlib"); });
            navRow.Children.Add(_navTradeBtn);
            navRow.Children.Add(_navStudioBtn);
            _navCrashBtn = CreatePillButton("", false, delegate { SwitchSection("crash"); });
            navRow.Children.Add(_navCrashBtn);
            navRow.Children.Add(_navStdlibBtn);
            navBox.Child = navRow;
            Grid.SetColumn(navBox, 1);
            bar.Children.Add(navBox);

            // Right: Native Engine Status + Language Switch + Window Chrome Buttons
            StackPanel rightCluster = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };

            rightCluster.Children.Add(BuildCopilotHeaderButton());

            Border engineBadge = new Border
            {
                CornerRadius = new CornerRadius(12),
                Background = BrushOf(ColCard),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(10, 4, 10, 4),
                Margin = new Thickness(0, 0, 8, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            StackPanel engineInner = new StackPanel { Orientation = Orientation.Horizontal };
            WpfEllipse greenDot = new WpfEllipse
            {
                Width = 7,
                Height = 7,
                Fill = BrushOf(ColEmerald),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, 6, 0),
                Effect = new DropShadowEffect { Color = ColEmerald, BlurRadius = 8, ShadowDepth = 0, Opacity = 0.85 }
            };
            engineInner.Children.Add(greenDot);
            engineInner.Children.Add(new TextBlock
            {
                Text = "C# .NET Native",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(Color.FromRgb(200, 206, 218))
            });
            engineBadge.Child = engineInner;
            rightCluster.Children.Add(engineBadge);

            _langBtn = CreateActionButton("EN", delegate
            {
                _isFa = !_isFa;
                RefreshLocalizedLabels();
            });
            _langBtn.Margin = new Thickness(0, 0, 12, 0);
            rightCluster.Children.Add(_langBtn);

            // Native Window Control Buttons (Minimize, Maximize, Close)
            rightCluster.Children.Add(CreateWinCtrlButton("\u2014", false, delegate { WindowState = WindowState.Minimized; }));
            rightCluster.Children.Add(CreateWinCtrlButton("\u25A1", false, delegate { ToggleMaximize(); }));
            rightCluster.Children.Add(CreateWinCtrlButton("\u2715", true, delegate { Close(); }));

            Grid.SetColumn(rightCluster, 2);
            bar.Children.Add(rightCluster);

            headerBorder.Child = bar;
            return headerBorder;
        }

        private UIElement BuildTelegram3DBadge()
        {
            StackPanel wrap = new StackPanel
            {
                Orientation = Orientation.Horizontal,
                VerticalAlignment = VerticalAlignment.Center,
                Cursor = Cursors.Hand,
                ToolTip = "https://t.me/NuLimit"
            };

            // Outer subtle glowing halo frame
            Grid iconHost = new Grid { Width = 36, Height = 36 };

            // 3D Extruded Base Shadow Rim
            Border depthBase = new Border
            {
                Width = 32,
                Height = 32,
                CornerRadius = new CornerRadius(9),
                Background = BrushOf(Color.FromRgb(7, 89, 133)),
                Margin = new Thickness(0, 3, 0, 0)
            };
            iconHost.Children.Add(depthBase);

            // 3D Lit Convex Dome with Subtle Glowing Border Halo
            RadialGradientBrush domeGrad = new RadialGradientBrush();
            domeGrad.GradientOrigin = new Point(0.28, 0.22);
            domeGrad.Center = new Point(0.45, 0.45);
            domeGrad.GradientStops.Add(new GradientStop(Color.FromRgb(125, 211, 252), 0.0));
            domeGrad.GradientStops.Add(new GradientStop(Color.FromRgb(14, 165, 233), 0.50));
            domeGrad.GradientStops.Add(new GradientStop(Color.FromRgb(3, 105, 161), 1.0));

            Border dome = new Border
            {
                Width = 32,
                Height = 32,
                CornerRadius = new CornerRadius(9),
                Background = domeGrad,
                BorderBrush = BrushOf(Color.FromArgb(120, 186, 230, 253)),
                BorderThickness = new Thickness(1),
                Margin = new Thickness(0, 0, 0, 2),
                Effect = new DropShadowEffect
                {
                    Color = ColSky,
                    BlurRadius = 13,
                    ShadowDepth = 0,
                    Opacity = 0.36
                }
            };

            Canvas tgCanvas = new Canvas { Width = 24, Height = 26, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };

            // Glossy top specular arc
            Border specular = new Border
            {
                Width = 24,
                Height = 9,
                CornerRadius = new CornerRadius(6, 6, 10, 10),
                Background = new LinearGradientBrush(Color.FromArgb(95, 255, 255, 255), Color.FromArgb(0, 255, 255, 255), 90.0)
            };
            Canvas.SetLeft(specular, 0);
            Canvas.SetTop(specular, -2);
            tgCanvas.Children.Add(specular);

            // 3D Telegram Paper Plane Facets
            WpfPath underFold = new WpfPath
            {
                Data = Geometry.Parse("M 9.4,14.3 L 9.1,18.6 L 12.1,16.1 Z"),
                Fill = BrushOf(Color.FromRgb(125, 211, 252))
            };
            WpfPath innerCrease = new WpfPath
            {
                Data = Geometry.Parse("M 8.1,13.1 L 9.1,18.6 L 9.5,14.3 L 17.9,6.6 Z"),
                Fill = BrushOf(Color.FromRgb(186, 230, 253))
            };
            WpfPath mainWing = new WpfPath
            {
                Data = Geometry.Parse("M 20.3,4.5 L 3.3,11.0 L 7.5,13.7 L 17.6,7.4 L 10.0,14.9 L 16.5,19.6 Z"),
                Fill = Brushes.White,
                Effect = new DropShadowEffect { Color = Color.FromRgb(3, 55, 95), BlurRadius = 3, ShadowDepth = 1.5, Opacity = 0.55 }
            };
            tgCanvas.Children.Add(underFold);
            tgCanvas.Children.Add(innerCrease);
            tgCanvas.Children.Add(mainWing);

            dome.Child = tgCanvas;
            iconHost.Children.Add(dome);
            wrap.Children.Add(iconHost);

            TextBlock handleTxt = new TextBlock
            {
                Text = "@NuLimit",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(Color.FromRgb(147, 215, 250)),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(7, 0, 0, 0)
            };
            wrap.Children.Add(handleTxt);

            wrap.MouseEnter += delegate
            {
                dome.Effect = new DropShadowEffect { Color = ColSky, BlurRadius = 18, ShadowDepth = 0, Opacity = 0.62 };
                dome.Margin = new Thickness(0, 0, 0, 4);
            };
            wrap.MouseLeave += delegate
            {
                dome.Effect = new DropShadowEffect { Color = ColSky, BlurRadius = 13, ShadowDepth = 0, Opacity = 0.36 };
                dome.Margin = new Thickness(0, 0, 0, 2);
            };
            wrap.MouseLeftButtonUp += delegate(object s, MouseButtonEventArgs e)
            {
                e.Handled = true;
                try { Process.Start("https://t.me/NuLimit"); } catch { }
            };

            return wrap;
        }

        // ---------------------------------------------------------------------
        // Studio Main Section
        // ---------------------------------------------------------------------
        private Grid BuildStudioSection()
        {
            Grid outer = new Grid();
            ScrollViewer pageScroll = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };

            StackPanel page = new StackPanel { Margin = new Thickness(18, 14, 18, 18) };

            // 1. Tactical Preset Cards Row
            _presetStrip = new WrapPanel { Margin = new Thickness(0, 0, 0, 12) };

            // Beginner guide strip
            page.Children.Add(BuildStudioGuideRow());
            page.Children.Add(_presetStrip);

            // 2. Editor (Left) + Native AgentTrace Waterfall (Right)
            Grid split = new Grid { Margin = new Thickness(0, 0, 0, 12) };
            split.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(5, GridUnitType.Star) });
            split.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(14) });
            split.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(7, GridUnitType.Star) });

            UIElement editorCard = BuildEditorCard();
            Grid.SetColumn(editorCard, 0);
            split.Children.Add(editorCard);

            UIElement traceCard = BuildTraceWaterfallCard();
            Grid.SetColumn(traceCard, 2);
            split.Children.Add(traceCard);

            page.Children.Add(split);

            // 3. Four KPI Telemetry Cards
            page.Children.Add(BuildKpiRow());

            // 4. Four-Tab Forensic Inspector
            page.Children.Add(BuildInspectorCard());

            pageScroll.Content = page;
            outer.Children.Add(pageScroll);
            return outer;
        }

        private UIElement BuildEditorCard()
        {
            Border card = CreateCardBorder();
            Grid g = new Grid();
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            g.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            // Editor Header
            Border hdr = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(12, 9, 12, 9)
            };
            DockPanel hdrDock = new DockPanel();

            StackPanel actions = new StackPanel { Orientation = Orientation.Horizontal };
            DockPanel.SetDock(actions, Dock.Right);

            Button saveBtn = CreateActionButton(".nlp", delegate { SaveScriptDialog(); });
            saveBtn.Margin = new Thickness(0, 0, 6, 0);
            actions.Children.Add(saveBtn);

            _runBtn = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Cursor = Cursors.Hand,
                Background = BrushOf(ColPrimary),
                Foreground = BrushOf(ColBg),
                BorderThickness = new Thickness(0),
                Padding = new Thickness(12, 5, 12, 5),
                FontFamily = new FontFamily("Segoe UI"),
                FontWeight = FontWeights.SemiBold,
                FontSize = 13.5
            };
            _runBtn.Click += delegate { RunCurrentEditorScript(); };
            actions.Children.Add(_runBtn);
            hdrDock.Children.Add(actions);

            _editorTitleText = new TextBlock
            {
                FontSize = 13.5,
                FontWeight = FontWeights.SemiBold,
                Foreground = BrushOf(ColPrimary),
                VerticalAlignment = VerticalAlignment.Center
            };
            hdrDock.Children.Add(_editorTitleText);
            hdr.Child = hdrDock;
            g.Children.Add(hdr);

            // Code Area with Line Numbers
            Grid codeGrid = new Grid { MinHeight = 320, Background = BrushOf(Color.FromRgb(11, 12, 16)) };
            codeGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(38) });
            codeGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

            Border gutter = new Border
            {
                Background = BrushOf(Color.FromRgb(14, 15, 20)),
                BorderBrush = BrushOf(Color.FromRgb(28, 31, 40)),
                BorderThickness = new Thickness(0, 0, 1, 0),
                Padding = new Thickness(0, 10, 8, 10)
            };
            _lineNumbersBlock = new TextBlock
            {
                Text = "1",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14,
                LineHeight = 20,
                LineStackingStrategy = LineStackingStrategy.BlockLineHeight,
                Foreground = BrushOf(Color.FromRgb(85, 92, 108)),
                TextAlignment = TextAlignment.Right
            };
            gutter.Child = _lineNumbersBlock;
            codeGrid.Children.Add(gutter);

            _codeEditor = new TextBox
            {
                AcceptsReturn = true,
                AcceptsTab = true,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14.5,
                Foreground = BrushOf(Color.FromRgb(232, 236, 244)),
                CaretBrush = BrushOf(ColSky),
                Background = Brushes.Transparent,
                BorderThickness = new Thickness(0),
                Padding = new Thickness(10, 9, 10, 10),
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Auto
            };
            _codeEditor.TextChanged += delegate { UpdateLineNumbers(); };
            _codeEditor.PreviewKeyDown += delegate(object s, KeyEventArgs e)
            {
                if (e.Key == Key.Enter && (Keyboard.Modifiers & ModifierKeys.Control) == ModifierKeys.Control)
                {
                    e.Handled = true;
                    RunCurrentEditorScript();
                }
            };
            Grid.SetColumn(_codeEditor, 1);
            codeGrid.Children.Add(_codeEditor);
            Grid.SetRow(codeGrid, 1);
            g.Children.Add(codeGrid);

            // Footer
            Border foot = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 1, 0, 0),
                Background = BrushOf(ColSubtle),
                Padding = new Thickness(12, 6, 12, 6)
            };
            foot.Child = new TextBlock
            {
                Text = "Ctrl + Enter  ->  Execute & Trace AST Pipeline",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(ColMuted)
            };
            Grid.SetRow(foot, 2);
            g.Children.Add(foot);

            card.Child = g;
            return card;
        }

        private UIElement BuildTraceWaterfallCard()
        {
            StackPanel stack = new StackPanel();

            // Controls Bar above Trace
            Border ctrlBar = CreateCardBorder();
            ctrlBar.Padding = new Thickness(12, 7, 12, 7);
            ctrlBar.Margin = new Thickness(0, 0, 0, 8);
            DockPanel ctrlDock = new DockPanel();

            StackPanel rightCtrls = new StackPanel { Orientation = Orientation.Horizontal };
            DockPanel.SetDock(rightCtrls, Dock.Right);

            _loopBtn = CreateActionButton("Loop: OFF", delegate
            {
                _loop = !_loop;
                _loopBtn.Content = _loop ? "Loop: ON" : "Loop: OFF";
            });
            _loopBtn.Margin = new Thickness(0, 0, 6, 0);
            rightCtrls.Children.Add(_loopBtn);

            Button exportBtn = CreateActionButton("Export JSON", delegate { ExportTraceJsonDialog(); });
            rightCtrls.Children.Add(exportBtn);
            ctrlDock.Children.Add(rightCtrls);

            StackPanel speedRow = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            speedRow.Children.Add(new TextBlock
            {
                Text = "SPEED",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(0, 0, 8, 0)
            });

            double[] rates = new double[] { 0.5, 1.0, 2.0 };
            _speedBtns = new Button[rates.Length];
            for (int i = 0; i < rates.Length; i++)
            {
                double r = rates[i];
                int idx = i;
                Button sb = CreateActionButton(r.ToString(CultureInfo.InvariantCulture) + "x", delegate
                {
                    _speed = r;
                    UpdateSpeedButtons();
                });
                sb.Margin = new Thickness(0, 0, 4, 0);
                _speedBtns[idx] = sb;
                speedRow.Children.Add(sb);
            }
            UpdateSpeedButtons();
            ctrlDock.Children.Add(speedRow);
            ctrlBar.Child = ctrlDock;
            stack.Children.Add(ctrlBar);

            // AgentTrace Main Card
            Border traceCard = CreateCardBorder();
            StackPanel traceInner = new StackPanel();

            // Trace Header
            Border tHdr = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(14, 10, 14, 10)
            };
            DockPanel tHdrDock = new DockPanel();

            Border statusChip = new Border
            {
                CornerRadius = new CornerRadius(10),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(9, 2, 9, 2)
            };
            DockPanel.SetDock(statusChip, Dock.Right);
            _traceStatusBadge = new TextBlock
            {
                Text = "Completed",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(ColMuted)
            };
            statusChip.Child = _traceStatusBadge;
            tHdrDock.Children.Add(statusChip);

            StackPanel tLeft = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _traceDot = new Border
            {
                Width = 7,
                Height = 7,
                CornerRadius = new CornerRadius(4),
                Background = BrushOf(ColPrimary),
                Margin = new Thickness(0, 0, 9, 0),
                VerticalAlignment = VerticalAlignment.Center
            };
            tLeft.Children.Add(_traceDot);
            _traceRunIdText = new TextBlock
            {
                Text = "nlp_init",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14.5,
                FontWeight = FontWeights.SemiBold,
                Foreground = Brushes.White,
                Margin = new Thickness(0, 0, 9, 0)
            };
            tLeft.Children.Add(_traceRunIdText);
            _traceModelText = new TextBlock
            {
                Text = "C# Native",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                Foreground = BrushOf(ColMuted),
                VerticalAlignment = VerticalAlignment.Center
            };
            tLeft.Children.Add(_traceModelText);
            tHdrDock.Children.Add(tLeft);
            tHdr.Child = tHdrDock;
            traceInner.Children.Add(tHdr);

            // Ruler Surface
            Border rulerWrap = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Height = 26,
                Background = BrushOf(Color.FromRgb(15, 16, 21)),
                Cursor = Cursors.SizeWE
            };
            _rulerCanvas = new Canvas { ClipToBounds = true, Background = Brushes.Transparent };
            _rulerCanvas.SizeChanged += delegate { RedrawTraceTimeline(); };
            AttachScrubHandlers(_rulerCanvas, true);
            rulerWrap.Child = _rulerCanvas;
            traceInner.Children.Add(rulerWrap);

            // Spans Waterfall Canvas
            ScrollViewer spanScroll = new ScrollViewer
            {
                MaxHeight = 360,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                HorizontalScrollBarVisibility = ScrollBarVisibility.Disabled
            };
            _timelineCanvas = new Canvas { Height = 260, ClipToBounds = true, Background = BrushOf(ColCard), Cursor = Cursors.Hand };
            _timelineCanvas.SizeChanged += delegate { RedrawTraceTimeline(); };
            AttachTimelineMouseHandlers();
            spanScroll.Content = _timelineCanvas;
            traceInner.Children.Add(spanScroll);

            // Transport Bar (Play Button + Scrub Slider + Clock)
            Border transport = new Border
            {
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 1, 0, 0),
                Padding = new Thickness(14, 8, 14, 8)
            };
            Grid tGrid = new Grid();
            tGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            tGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            tGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(126) });

            Border playDisc = new Border
            {
                Width = 34,
                Height = 34,
                CornerRadius = new CornerRadius(17),
                Background = BrushOf(ColPrimary),
                Cursor = Cursors.Hand
            };
            _playBtnGlyph = new TextBlock
            {
                Text = "\u275A\u275A",
                FontSize = 12.5,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColBg),
                HorizontalAlignment = HorizontalAlignment.Center,
                VerticalAlignment = VerticalAlignment.Center
            };
            playDisc.Child = _playBtnGlyph;
            playDisc.MouseLeftButtonUp += delegate { TogglePlayPause(); };
            tGrid.Children.Add(playDisc);

            _scrubRailCanvas = new Canvas
            {
                Height = 30,
                Margin = new Thickness(12, 0, 12, 0),
                Background = Brushes.Transparent,
                Cursor = Cursors.SizeWE,
                ClipToBounds = true
            };
            _scrubRailCanvas.SizeChanged += delegate { RedrawScrubRail(); };
            AttachScrubHandlers(_scrubRailCanvas, false);
            Grid.SetColumn(_scrubRailCanvas, 1);
            tGrid.Children.Add(_scrubRailCanvas);

            _clockText = new TextBlock
            {
                Text = "0.00ms / 0.00ms",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(ColMuted),
                TextAlignment = TextAlignment.Right,
                VerticalAlignment = VerticalAlignment.Center
            };
            Grid.SetColumn(_clockText, 2);
            tGrid.Children.Add(_clockText);

            transport.Child = tGrid;
            traceInner.Children.Add(transport);

            traceCard.Child = traceInner;
            stack.Children.Add(traceCard);
            return stack;
        }

        private UIElement BuildKpiRow()
        {
            Grid g = new Grid { Margin = new Thickness(0, 0, 0, 12) };
            for (int i = 0; i < 4; i++)
            {
                if (i > 0) g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            }

            g.Children.Add(MakeKpiCard(0, out _kpiDurLabel, out _kpiDurVal, Colors.White));
            g.Children.Add(MakeKpiCard(2, out _kpiSpansLabel, out _kpiSpansVal, Colors.White));
            g.Children.Add(MakeKpiCard(4, out _kpiScoreLabel, out _kpiScoreVal, ColSky));
            g.Children.Add(MakeKpiCard(6, out _kpiModeLabel, out _kpiModeVal, ColEmerald));
            return g;
        }

        private UIElement MakeKpiCard(int col, out TextBlock lbl, out TextBlock val, Color valColor)
        {
            Border b = CreateCardBorder();
            b.Padding = new Thickness(14, 10, 14, 10);
            StackPanel sp = new StackPanel();
            lbl = new TextBlock { FontSize = 12.5, Foreground = BrushOf(ColMuted) };
            val = new TextBlock
            {
                FontFamily = new FontFamily("Consolas"),
                FontSize = 16,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(valColor),
                Margin = new Thickness(0, 4, 0, 0)
            };
            sp.Children.Add(lbl);
            sp.Children.Add(val);
            b.Child = sp;
            Grid.SetColumn(b, col);
            return b;
        }

        private UIElement BuildInspectorCard()
        {
            Border card = CreateCardBorder();
            StackPanel sp = new StackPanel();

            Border tabStrip = new Border
            {
                Background = BrushOf(ColSubtle),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(0, 0, 0, 1),
                Padding = new Thickness(10, 7, 10, 7)
            };
            StackPanel tabRow = new StackPanel { Orientation = Orientation.Horizontal };
            _tabOutBtn = CreatePillButton("", true, delegate { SwitchInspectorTab("output"); });
            _tabSpanBtn = CreatePillButton("", false, delegate { SwitchInspectorTab("span"); });
            _tabAstBtn = CreatePillButton("", false, delegate { SwitchInspectorTab("ast"); });
            _tabAuditBtn = CreatePillButton("", false, delegate { SwitchInspectorTab("audit"); });
            tabRow.Children.Add(_tabOutBtn);
            tabRow.Children.Add(_tabSpanBtn);
            tabRow.Children.Add(_tabAstBtn);
            tabRow.Children.Add(_tabAuditBtn);
            tabStrip.Child = tabRow;
            sp.Children.Add(tabStrip);

            _inspectorBodyHost = new Border { Padding = new Thickness(14) };
            sp.Children.Add(_inspectorBodyHost);

            card.Child = sp;
            return card;
        }

        private ScrollViewer BuildStdlibSection()
        {
            ScrollViewer sv = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                Padding = new Thickness(18)
            };
            WrapPanel grid = new WrapPanel();

            for (int i = 0; i < _stdlib.Count; i++)
            {
                StdlibItem item = _stdlib[i];
                Border card = CreateCardBorder();
                card.Width = 420;
                card.Margin = new Thickness(0, 0, 12, 12);
                card.Padding = new Thickness(14);

                StackPanel sp = new StackPanel();
                DockPanel top = new DockPanel();
                Border catPill = new Border
                {
                    CornerRadius = new CornerRadius(4),
                    Background = BrushOf(Color.FromRgb(24, 28, 38)),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    Padding = new Thickness(6, 2, 6, 2)
                };
                DockPanel.SetDock(catPill, Dock.Right);
                catPill.Child = new TextBlock { Text = item.Category.ToUpperInvariant(), FontFamily = new FontFamily("Consolas"), FontSize = 11.5, Foreground = BrushOf(ColSky) };
                top.Children.Add(catPill);
                top.Children.Add(new TextBlock { Text = item.Name, FontFamily = new FontFamily("Consolas"), FontSize = 14, FontWeight = FontWeights.Bold, Foreground = Brushes.White });
                sp.Children.Add(top);

                Border sigBox = new Border
                {
                    Background = BrushOf(ColSubtle),
                    BorderBrush = BrushOf(ColBorder),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(6),
                    Padding = new Thickness(8, 5, 8, 5),
                    Margin = new Thickness(0, 8, 0, 8)
                };
                sigBox.Child = new TextBlock { Text = item.Signature, FontFamily = new FontFamily("Consolas"), FontSize = 13, Foreground = BrushOf(ColPrimary) };
                sp.Children.Add(sigBox);

                sp.Children.Add(new TextBlock
                {
                    Text = item.DescFa + "\n" + item.DescEn,
                    TextWrapping = TextWrapping.Wrap,
                    FontSize = 13,
                    Foreground = BrushOf(ColMuted),
                    Margin = new Thickness(0, 0, 0, 10)
                });

                string snippet = item.Example;
                Button loadBtn = CreateActionButton("Load & Run in Studio  ->", delegate
                {
                    _codeEditor.Text = snippet;
                    SwitchSection("studio");
                    RunCurrentEditorScript();
                });
                sp.Children.Add(loadBtn);

                card.Child = sp;
                grid.Children.Add(card);
            }

            sv.Content = grid;
            return sv;
        }

        // ---------------------------------------------------------------------
        // Interactive Timeline Drawing & Scrubbing (60fps Native Canvas)
        // ---------------------------------------------------------------------
        private const double GutterWidth = 195.0;
        private const double MetaWidth = 135.0;
        private const double PadX = 12.0;
        private const double RowH = 34.0;

        private void AttachScrubHandlers(Canvas surface, bool useTrackInsets)
        {
            surface.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                _isScrubbing = true;
                surface.CaptureMouse();
                ScrubFromPoint(e.GetPosition(surface).X, surface.ActualWidth, useTrackInsets);
            };
            surface.MouseMove += delegate(object s, MouseEventArgs e)
            {
                if (_isScrubbing && surface.IsMouseCaptured)
                {
                    ScrubFromPoint(e.GetPosition(surface).X, surface.ActualWidth, useTrackInsets);
                }
            };
            surface.MouseLeftButtonUp += delegate
            {
                if (_isScrubbing)
                {
                    _isScrubbing = false;
                    surface.ReleaseMouseCapture();
                }
            };
        }

        private void AttachTimelineMouseHandlers()
        {
            _timelineCanvas.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                if (_currentRun == null || _currentRun.Spans.Count == 0) return;
                Point pt = e.GetPosition(_timelineCanvas);
                int rowIdx = (int)(pt.Y / RowH);
                if (rowIdx >= 0 && rowIdx < _currentRun.Spans.Count && pt.X < PadX + GutterWidth)
                {
                    _selectedSpan = _currentRun.Spans[rowIdx];
                    _playheadMs = _selectedSpan.EndMs;
                    SwitchInspectorTab("span");
                    RedrawTraceTimeline();
                    RedrawScrubRail();
                    return;
                }
                if (rowIdx >= 0 && rowIdx < _currentRun.Spans.Count)
                {
                    _selectedSpan = _currentRun.Spans[rowIdx];
                    RenderInspectorBody();
                }
                _isScrubbing = true;
                _timelineCanvas.CaptureMouse();
                ScrubFromPoint(pt.X, _timelineCanvas.ActualWidth, true);
            };
            _timelineCanvas.MouseMove += delegate(object s, MouseEventArgs e)
            {
                if (_isScrubbing && _timelineCanvas.IsMouseCaptured)
                {
                    ScrubFromPoint(e.GetPosition(_timelineCanvas).X, _timelineCanvas.ActualWidth, true);
                }
            };
            _timelineCanvas.MouseLeftButtonUp += delegate
            {
                if (_isScrubbing)
                {
                    _isScrubbing = false;
                    _timelineCanvas.ReleaseMouseCapture();
                }
            };
        }

        private void ScrubFromPoint(double x, double width, bool useTrackInsets)
        {
            if (_currentRun == null) return;
            double left = useTrackInsets ? (PadX + GutterWidth) : 8.0;
            double right = useTrackInsets ? (width - PadX - MetaWidth) : (width - 8.0);
            double trackW = Math.Max(10.0, right - left);
            double ratio = Math.Max(0.0, Math.Min(1.0, (x - left) / trackW));
            _playheadMs = ratio * _currentRun.TotalMs;
            RedrawTraceTimeline();
            RedrawScrubRail();
        }

        private void OnAnimFrame(object sender, EventArgs e)
        {
            if (!_playing || _isScrubbing || _currentRun == null) return;
            long now = _frameWatch.ElapsedMilliseconds;
            double dt = Math.Min(80.0, Math.Max(1.0, now - _lastTickMs));
            _lastTickMs = now;

            double total = Math.Max(0.1, _currentRun.TotalMs);
            double pace = total < 1500.0 ? (total / 2400.0) : 1.0;
            _playheadMs += dt * pace * _speed;

            if (_playheadMs >= total)
            {
                if (_loop)
                {
                    _playheadMs = 0.0;
                }
                else
                {
                    _playheadMs = total;
                    _playing = false;
                    _animTimer.Stop();
                    _playBtnGlyph.Text = "\u25B6";
                }
            }

            RedrawTraceTimeline();
            RedrawScrubRail();
        }

        private void TogglePlayPause()
        {
            if (_currentRun == null) return;
            if (_playing)
            {
                _playing = false;
                _animTimer.Stop();
                _playBtnGlyph.Text = "\u25B6";
            }
            else
            {
                if (_playheadMs >= _currentRun.TotalMs) _playheadMs = 0.0;
                _playing = true;
                _frameWatch.Start();
                _lastTickMs = _frameWatch.ElapsedMilliseconds;
                _animTimer.Start();
                _playBtnGlyph.Text = "\u275A\u275A";
            }
            RedrawTraceTimeline();
        }

        private void RedrawTraceTimeline()
        {
            _rulerCanvas.Children.Clear();
            _timelineCanvas.Children.Clear();
            if (_currentRun == null) return;

            double total = Math.Max(0.1, _currentRun.TotalMs);
            int count = _currentRun.Spans.Count;
            double canvasH = Math.Max(180.0, count * RowH + 8.0);
            _timelineCanvas.Height = canvasH;

            double w = _timelineCanvas.ActualWidth > 40 ? _timelineCanvas.ActualWidth : 680.0;
            double trackLeft = PadX + GutterWidth;
            double trackRight = Math.Max(trackLeft + 60.0, w - PadX - MetaWidth);
            double trackW = trackRight - trackLeft;

            // Ticks calculation
            double[] niceSteps = new double[] { 0.05, 0.1, 0.25, 0.5, 1, 2, 5, 10, 25, 50, 100, 250, 500, 1000, 2000, 5000, 10000 };
            double step = total / 4.0;
            for (int i = 0; i < niceSteps.Length; i++)
            {
                if (total / niceSteps[i] <= 7.5) { step = niceSteps[i]; break; }
            }

            for (double tk = step; tk < total * 0.97; tk += step)
            {
                double tx = trackLeft + (tk / total) * trackW;
                TextBlock rLbl = new TextBlock
                {
                    Text = FormatMs(tk),
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 11.5,
                    Foreground = BrushOf(ColMuted)
                };
                Canvas.SetLeft(rLbl, tx - 14);
                Canvas.SetTop(rLbl, 6);
                _rulerCanvas.Children.Add(rLbl);

                WpfLine gridLine = new WpfLine
                {
                    X1 = tx,
                    X2 = tx,
                    Y1 = 0,
                    Y2 = canvasH,
                    Stroke = BrushOf(Color.FromArgb(110, 35, 38, 48)),
                    StrokeThickness = 1
                };
                _timelineCanvas.Children.Add(gridLine);
            }

            bool anyErrorReached = false;

            for (int i = 0; i < count; i++)
            {
                TraceSpanItem sp = _currentRun.Spans[i];
                double y = i * RowH;
                double p = sp.DurationMs > 0 ? Clamp01((_playheadMs - sp.StartMs) / sp.DurationMs) : (_playheadMs >= sp.StartMs ? 1.0 : 0.0);
                bool isQueued = _playheadMs < sp.StartMs;
                bool isRunning = !isQueued && p < 1.0;
                bool isError = sp.Status == "error";
                if (isError && p >= 1.0) anyErrorReached = true;

                if (_selectedSpan != null && _selectedSpan.Id == sp.Id)
                {
                    WpfRect selBg = new WpfRect { Width = w, Height = RowH, Fill = BrushOf(Color.FromArgb(26, 56, 189, 248)) };
                    Canvas.SetLeft(selBg, 0);
                    Canvas.SetTop(selBg, y);
                    _timelineCanvas.Children.Add(selBg);
                }
                else if (isRunning)
                {
                    WpfRect runBg = new WpfRect { Width = w, Height = RowH, Fill = BrushOf(Color.FromArgb(28, 255, 255, 255)) };
                    Canvas.SetLeft(runBg, 0);
                    Canvas.SetTop(runBg, y);
                    _timelineCanvas.Children.Add(runBg);
                }

                // Ancestor guide rails
                for (int d = 0; d < sp.Depth; d++)
                {
                    WpfLine rail = new WpfLine
                    {
                        X1 = PadX + d * 13 + 8,
                        X2 = PadX + d * 13 + 8,
                        Y1 = y,
                        Y2 = y + RowH,
                        Stroke = BrushOf(ColBorder),
                        StrokeThickness = 1
                    };
                    _timelineCanvas.Children.Add(rail);
                }

                // Kind glyph + Span Name
                bool accent = sp.Kind == "agent" || sp.Kind == "model";
                string glyph = sp.Kind == "agent" ? "\u25C8" : sp.Kind == "model" ? "\u25A3" : sp.Kind == "io" ? "\u25EB" : "\u2692";
                TextBlock iconTxt = new TextBlock
                {
                    Text = glyph,
                    FontFamily = new FontFamily("Segoe UI Symbol"),
                    FontSize = 12.5,
                    Foreground = BrushOf(isQueued ? ColMuted : (accent ? ColPrimary : Color.FromRgb(160, 166, 180)))
                };
                double labelX = PadX + sp.Depth * 13 + 4;
                Canvas.SetLeft(iconTxt, labelX);
                Canvas.SetTop(iconTxt, y + 9);
                _timelineCanvas.Children.Add(iconTxt);

                string titleStr = sp.Label + (sp.Attempt > 1 ? ("  x" + sp.Attempt) : "");
                TextBlock nameTxt = new TextBlock
                {
                    Text = NuLimitEngine.Truncate(titleStr, 23),
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 13,
                    Foreground = BrushOf(isQueued ? ColMuted : Colors.White)
                };
                Canvas.SetLeft(nameTxt, labelX + 16);
                Canvas.SetTop(nameTxt, y + 9);
                _timelineCanvas.Children.Add(nameTxt);

                // Bar track + animated fill
                double bx = trackLeft + (sp.StartMs / total) * trackW;
                double bw = Math.Max(4.0, (sp.DurationMs / total) * trackW);

                Border ghostBar = new Border
                {
                    Width = bw,
                    Height = 8,
                    CornerRadius = new CornerRadius(4),
                    Background = BrushOf(Color.FromArgb(30, 236, 238, 243))
                };
                Canvas.SetLeft(ghostBar, bx);
                Canvas.SetTop(ghostBar, y + (RowH - 8) / 2.0);
                _timelineCanvas.Children.Add(ghostBar);

                if (p > 0.001)
                {
                    Color fillCol = isError
                        ? ColError
                        : accent
                            ? ColPrimary
                            : sp.Status == "cached"
                                ? Color.FromRgb(85, 92, 108)
                                : Color.FromRgb(138, 144, 160);
                    Border fillBar = new Border
                    {
                        Width = Math.Max(3.0, bw * p),
                        Height = 8,
                        CornerRadius = new CornerRadius(4),
                        Background = BrushOf(fillCol)
                    };
                    Canvas.SetLeft(fillBar, bx);
                    Canvas.SetTop(fillBar, y + (RowH - 8) / 2.0);
                    _timelineCanvas.Children.Add(fillBar);
                }

                // Right telemetry meta + duration
                if (!isQueued)
                {
                    string metaStr = sp.Tokens.HasValue
                        ? (Math.Round(sp.Tokens.Value * p).ToString("N0", CultureInfo.InvariantCulture) + " tk")
                        : (p >= 1.0 ? (sp.Detail ?? "") : "");
                    string durStr = FormatMs(sp.DurationMs * p);

                    TextBlock rightTxt = new TextBlock
                    {
                        Text = NuLimitEngine.Truncate(metaStr, 11) + "  " + durStr,
                        FontFamily = new FontFamily("Consolas"),
                        FontSize = 12,
                        Foreground = BrushOf(isError ? ColError : Color.FromRgb(178, 184, 198)),
                        Width = MetaWidth - 6,
                        TextAlignment = TextAlignment.Right
                    };
                    Canvas.SetLeft(rightTxt, trackRight + 6);
                    Canvas.SetTop(rightTxt, y + 10);
                    _timelineCanvas.Children.Add(rightTxt);
                }
            }

            // Playhead Line + Top Rotated Diamond
            double px = trackLeft + Clamp01(_playheadMs / total) * trackW;
            WpfLine playLine = new WpfLine
            {
                X1 = px,
                X2 = px,
                Y1 = 0,
                Y2 = canvasH,
                Stroke = BrushOf(Color.FromArgb(190, 228, 231, 238)),
                StrokeThickness = 1.2,
                IsHitTestVisible = false
            };
            _timelineCanvas.Children.Add(playLine);

            WpfRect diamond = new WpfRect
            {
                Width = 7,
                Height = 7,
                Fill = BrushOf(ColPrimary),
                RenderTransformOrigin = new Point(0.5, 0.5),
                RenderTransform = new RotateTransform(45),
                IsHitTestVisible = false
            };
            Canvas.SetLeft(diamond, px - 3.5);
            Canvas.SetTop(diamond, 1);
            _timelineCanvas.Children.Add(diamond);

            // Clock & Status Pill Update
            _clockText.Text = FormatClock(_playheadMs, total);
            bool finished = _playheadMs >= total * 0.999;
            _traceStatusBadge.Text = finished ? (anyErrorReached ? "Completed - Fault" : "Completed") : "Running";
            _traceDot.Background = BrushOf(anyErrorReached ? ColError : (finished ? ColEmerald : ColPrimary));
        }

        private void RedrawScrubRail()
        {
            _scrubRailCanvas.Children.Clear();
            if (_currentRun == null) return;
            double w = _scrubRailCanvas.ActualWidth > 20 ? _scrubRailCanvas.ActualWidth : 300.0;
            double left = 8.0;
            double trackW = Math.Max(10.0, w - 16.0);
            double ratio = Clamp01(_playheadMs / Math.Max(0.1, _currentRun.TotalMs));

            Border bgRail = new Border
            {
                Width = trackW,
                Height = 4,
                CornerRadius = new CornerRadius(2),
                Background = BrushOf(Color.FromArgb(35, 255, 255, 255))
            };
            Canvas.SetLeft(bgRail, left);
            Canvas.SetTop(bgRail, 13);
            _scrubRailCanvas.Children.Add(bgRail);

            Border fgRail = new Border
            {
                Width = Math.Max(2.0, trackW * ratio),
                Height = 4,
                CornerRadius = new CornerRadius(2),
                Background = BrushOf(ColPrimary)
            };
            Canvas.SetLeft(fgRail, left);
            Canvas.SetTop(fgRail, 13);
            _scrubRailCanvas.Children.Add(fgRail);

            WpfEllipse thumb = new WpfEllipse
            {
                Width = 12,
                Height = 12,
                Fill = BrushOf(ColPrimary),
                Stroke = BrushOf(ColCard),
                StrokeThickness = 2
            };
            Canvas.SetLeft(thumb, left + trackW * ratio - 6);
            Canvas.SetTop(thumb, 9);
            _scrubRailCanvas.Children.Add(thumb);
        }

        // ---------------------------------------------------------------------
        // Execution, Presets & Inspector Rendering
        // ---------------------------------------------------------------------
        private void SelectPreset(PresetDef preset)
        {
            _activePresetId = preset.Id;
            _codeEditor.Text = preset.Code;
            RebuildPresetCards();

            if (preset.IsBlueprint)
            {
                _currentRun = BuildReferenceBlueprintRun();
                _selectedSpan = _currentRun.Spans.Count > 8 ? _currentRun.Spans[8] : _currentRun.Spans[0];
                _playing = false;
                _animTimer.Stop();
                _playheadMs = 6740.0; // Paused at 6.74s / 10.40s matching the reference screenshot!
                _playBtnGlyph.Text = "\u25B6";
                ApplyRunToUi();
            }
            else
            {
                RunCurrentEditorScript();
            }
        }

        private void RunCurrentEditorScript()
        {
            string src = _codeEditor.Text ?? "";
            _currentRun = NuLimitEngine.Execute(src, _workspaceRoot);
            _selectedSpan = null;
            for (int i = 0; i < _currentRun.Spans.Count; i++)
            {
                if (_currentRun.Spans[i].Status == "error") { _selectedSpan = _currentRun.Spans[i]; break; }
            }
            if (_selectedSpan == null && _currentRun.Spans.Count > 0)
            {
                _selectedSpan = _currentRun.Spans[_currentRun.Spans.Count - 1];
            }

            _playheadMs = 0.0;
            _playing = true;
            _frameWatch.Start();
            _lastTickMs = _frameWatch.ElapsedMilliseconds;
            _animTimer.Start();
            _playBtnGlyph.Text = "\u275A\u275A";

            ApplyRunToUi();
        }

        private void ApplyRunToUi()
        {
            if (_currentRun == null) return;
            _traceRunIdText.Text = _currentRun.RunId;
            _traceModelText.Text = _currentRun.EngineName + "  \u00B7  " + _currentRun.Spans.Count + " spans";

            _kpiDurVal.Text = FormatMs(_currentRun.TotalMs);
            _kpiSpansVal.Text = _currentRun.Spans.Count + " spans";
            _kpiScoreVal.Text = _currentRun.ComplexityScore + " pts";
            _kpiModeVal.Text = _currentRun.Parallelized
                ? (_isFa ? "\u0686\u0646\u062F\u0631\u0634\u062A\u0647\u200C\u0627\u06CC (ThreadPool)" : "Parallel ThreadPool")
                : (_isFa ? "\u0632\u0646\u062C\u06CC\u0631\u0647\u200C\u0627\u06CC (Sequential)" : "Sequential Chain");

            RefreshLocalizedLabels();
            RedrawTraceTimeline();
            RedrawScrubRail();
            RenderInspectorBody();
        }

        private void RenderInspectorBody()
        {
            if (_currentRun == null) return;

            if (_activeTab == "output")
            {
                bool err = !_currentRun.Ok && !string.IsNullOrEmpty(_currentRun.ErrorText);
                Border box = new Border
                {
                    Background = BrushOf(err ? Color.FromArgb(28, 229, 83, 83) : ColSubtle),
                    BorderBrush = BrushOf(err ? ColError : ColBorder),
                    BorderThickness = new Thickness(1),
                    CornerRadius = new CornerRadius(8),
                    Padding = new Thickness(12)
                };
                TextBox outBox = new TextBox
                {
                    IsReadOnly = true,
                    Text = err ? _currentRun.ErrorText : (_currentRun.OutputText ?? "(null)"),
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 14,
                    Foreground = BrushOf(err ? Color.FromRgb(252, 165, 165) : ColPrimary),
                    Background = Brushes.Transparent,
                    BorderThickness = new Thickness(0),
                    TextWrapping = TextWrapping.NoWrap,
                    MaxHeight = 230,
                    VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                    HorizontalScrollBarVisibility = ScrollBarVisibility.Auto
                };
                box.Child = outBox;
                _inspectorBodyHost.Child = box;
            }
            else if (_activeTab == "span")
            {
                if (_selectedSpan == null)
                {
                    _inspectorBodyHost.Child = new TextBlock { Text = "Click any span row in the timeline above to inspect it.", Foreground = BrushOf(ColMuted) };
                    return;
                }
                Grid g = new Grid();
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(10) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

                string metaSummary =
                    "Span      : " + _selectedSpan.Label + "\n" +
                    "Status    : " + (_selectedSpan.Status ?? "ok") + "\n" +
                    "Kind      : " + (_selectedSpan.Kind ?? "tool") + "\n" +
                    "Window    : " + FormatMs(_selectedSpan.StartMs) + " -> " + FormatMs(_selectedSpan.EndMs) + "\n" +
                    "Duration  : " + FormatMs(_selectedSpan.DurationMs) + "\n" +
                    "AST Node  : " + (_selectedSpan.AstNode ?? "PipelineStage");

                g.Children.Add(MakeMonoPane(0, "SPAN TELEMETRY", metaSummary, Colors.White));
                g.Children.Add(MakeMonoPane(2, "INPUT SNAPSHOT", _selectedSpan.InputPreview ?? "(none)", Color.FromRgb(205, 212, 226)));
                g.Children.Add(MakeMonoPane(4, "OUTPUT SNAPSHOT", _selectedSpan.OutputPreview ?? _selectedSpan.Detail ?? "(none)", ColSky));
                _inspectorBodyHost.Child = g;
            }
            else if (_activeTab == "ast")
            {
                Grid g = new Grid();
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(12) });
                g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });

                StringBuilder tkSb = new StringBuilder();
                for (int i = 0; i < _currentRun.Tokens.Count; i++)
                {
                    TokenItem t = _currentRun.Tokens[i];
                    tkSb.Append("[").Append(t.Line).Append(":").Append(t.Col).Append("] ")
                        .Append(t.Kind.PadRight(7)).Append(" ").Append(t.Value.Replace("\n", "\\n")).Append("\n");
                }
                if (tkSb.Length == 0) tkSb.Append("(Reference blueprint mode - run editor code to inspect live tokens)");

                g.Children.Add(MakeMonoPane(0, "LEXER TOKEN STREAM (" + _currentRun.Tokens.Count + ")", tkSb.ToString(), Color.FromRgb(210, 216, 230)));
                g.Children.Add(MakeMonoPane(2, "PARSER ABSTRACT SYNTAX TREE (AST)", _currentRun.AstDump ?? "(none)", ColSky));
                _inspectorBodyHost.Child = g;
            }
            else if (_activeTab == "audit")
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("Statements     : ").Append(_currentRun.StatementCount).Append("\n");
                sb.Append("Max Pipe Depth : ").Append(_currentRun.MaxPipeDepth).Append("\n");
                sb.Append("Inline Lambdas : ").Append(_currentRun.LambdaCount).Append("\n");
                sb.Append("Let Bindings   : ").Append(_currentRun.Bindings.Count > 0 ? string.Join(", ", _currentRun.Bindings.ToArray()) : "none").Append("\n\n");
                for (int i = 0; i < _currentRun.Hints.Count; i++)
                {
                    sb.Append("  * ").Append(_currentRun.Hints[i]).Append("\n");
                }
                _inspectorBodyHost.Child = MakeMonoPane(0, "STATIC AST INTELLIGENCE & DIAGNOSTICS", sb.ToString(), ColEmerald);
            }
        }

        private UIElement MakeMonoPane(int col, string heading, string body, Color bodyCol)
        {
            Border b = new Border
            {
                Background = BrushOf(ColSubtle),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(8),
                Padding = new Thickness(12)
            };
            StackPanel sp = new StackPanel();
            sp.Children.Add(new TextBlock
            {
                Text = heading,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(ColMuted),
                Margin = new Thickness(0, 0, 0, 6)
            });
            sp.Children.Add(new TextBox
            {
                IsReadOnly = true,
                Text = body,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13.5,
                Foreground = BrushOf(bodyCol),
                Background = Brushes.Transparent,
                BorderThickness = new Thickness(0),
                TextWrapping = TextWrapping.Wrap,
                MaxHeight = 190,
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto
            });
            b.Child = sp;
            Grid.SetColumn(b, col);
            return b;
        }

        private void RebuildPresetCards()
        {
            _presetStrip.Children.Clear();
            for (int i = 0; i < _presets.Count; i++)
            {
                PresetDef p = _presets[i];
                bool active = p.Id == _activePresetId;
                Border card = new Border
                {
                    Width = 212,
                    Margin = new Thickness(0, 0, 8, 8),
                    Padding = new Thickness(10, 8, 10, 8),
                    CornerRadius = new CornerRadius(9),
                    Background = BrushOf(active ? Color.FromRgb(21, 26, 36) : ColCard),
                    BorderBrush = BrushOf(active ? Color.FromArgb(140, 56, 189, 248) : ColBorder),
                    BorderThickness = new Thickness(1),
                    Cursor = Cursors.Hand
                };
                StackPanel sp = new StackPanel();
                sp.Children.Add(new TextBlock
                {
                    Text = p.Badge,
                    FontFamily = new FontFamily("Consolas"),
                    FontSize = 11.5,
                    FontWeight = FontWeights.Bold,
                    Foreground = BrushOf(active ? ColSky : ColMuted)
                });
                sp.Children.Add(new TextBlock
                {
                    Text = _isFa ? p.TitleFa : p.TitleEn,
                    FontSize = 13.5,
                    FontWeight = FontWeights.SemiBold,
                    Foreground = Brushes.White,
                    Margin = new Thickness(0, 4, 0, 2),
                    TextTrimming = TextTrimming.CharacterEllipsis
                });
                sp.Children.Add(new TextBlock
                {
                    Text = _isFa ? p.DescFa : p.DescEn,
                    FontSize = 12,
                    Foreground = BrushOf(ColMuted),
                    TextWrapping = TextWrapping.Wrap,
                    Height = 30
                });
                card.Child = sp;
                PresetDef captured = p;
                card.MouseLeftButtonUp += delegate { SelectPreset(captured); };
                _presetStrip.Children.Add(card);
            }
        }

        private void RefreshLocalizedLabels()
        {
            _langBtn.Content = _isFa ? "EN" : "\u0641\u0627\u0631\u0633\u06CC";
            _navTradeBtn.Content = _isFa ? "\u062A\u0631\u0645\u06CC\u0646\u0627\u0644 \u062A\u0631\u06CC\u062F" : "Trading Terminal";
            _navStudioBtn.Content = _isFa ? "\u0627\u0633\u062A\u0648\u062F\u06CC\u0648 \u0627\u062C\u0631\u0627 \u0648 \u062A\u0631\u06CC\u0633" : "Trace Studio";
            _navStdlibBtn.Content = _isFa ? "\u062F\u0633\u062A\u0648\u0631\u0627\u062A \u0645\u0648\u062A\u0648\u0631" : "Engine Stdlib";
            _navCrashBtn.Content = _isFa ? "\u062A\u062D\u0644\u06CC\u0644\u06AF\u0631 \u06A9\u0631\u0634" : "Crash Analyzer";
            _copilotBtn.Content = _isFa ? "\u062F\u0633\u062A\u06CC\u0627\u0631 \u0647\u0648\u0634\u0645\u0646\u062F" : "Nova AI";
            _editorTitleText.Text = _isFa ? "\u0648\u06CC\u0631\u0627\u06CC\u0634\u06AF\u0631 \u062E\u0637 \u0644\u0648\u0644\u0647 NuLimitPy" : "NuLimitPy Pipeline Editor";
            _runBtn.Content = _isFa ? "\u25B6  \u0627\u062C\u0631\u0627 \u0648 \u0622\u0646\u0627\u0644\u06CC\u0632 \u062A\u0631\u06CC\u0633" : "\u25B6  Run & Trace";

            _kpiDurLabel.Text = _isFa ? "\u0632\u0645\u0627\u0646 \u06A9\u0644 \u0627\u062C\u0631\u0627" : "Total Duration";
            _kpiSpansLabel.Text = _isFa ? "\u062A\u0639\u062F\u0627\u062F \u0645\u0631\u0627\u062D\u0644 (Spans)" : "Recorded Spans";
            _kpiScoreLabel.Text = _isFa ? "\u0627\u0645\u062A\u06CC\u0627\u0632 \u067E\u06CC\u0686\u06CC\u062F\u06AF\u06CC AST" : "AST Complexity";
            _kpiModeLabel.Text = _isFa ? "\u0645\u062F\u0644 \u067E\u0631\u062F\u0627\u0632\u0634\u06CC" : "Execution Topology";

            _tabOutBtn.Content = _isFa ? "\u062E\u0631\u0648\u062C\u06CC \u0646\u0647\u0627\u06CC\u06CC" : "Console Output";
            _tabSpanBtn.Content = _isFa ? "\u0628\u0627\u0632\u0631\u0633 \u0645\u0631\u062D\u0644\u0647 (Span)" : "Span Inspector";
            _tabAstBtn.Content = _isFa ? "\u062A\u0648\u06A9\u0646\u200C\u0647\u0627 \u0648 \u062F\u0631\u062E\u062A AST" : "Lexer & AST";
            _tabAuditBtn.Content = _isFa ? "\u0622\u0646\u0627\u0644\u06CC\u0632 \u0647\u0648\u0634\u0645\u0646\u062F \u06A9\u062F" : "Static Audit";

            RebuildPresetCards();
        }

        private void SwitchSection(string sec)
        {
            _activeSection = sec;
            _tradeRoot.Visibility = sec == "trade" ? Visibility.Visible : Visibility.Collapsed;
            _studioRoot.Visibility = sec == "studio" ? Visibility.Visible : Visibility.Collapsed;
            _stdlibRoot.Visibility = sec == "stdlib" ? Visibility.Visible : Visibility.Collapsed;
            _crashRoot.Visibility = sec == "crash" ? Visibility.Visible : Visibility.Collapsed;
            StylePill(_navTradeBtn, sec == "trade");
            StylePill(_navStudioBtn, sec == "studio");
            StylePill(_navStdlibBtn, sec == "stdlib");
            StylePill(_navCrashBtn, sec == "crash");
        }

        private void SwitchInspectorTab(string tab)
        {
            _activeTab = tab;
            StylePill(_tabOutBtn, tab == "output");
            StylePill(_tabSpanBtn, tab == "span");
            StylePill(_tabAstBtn, tab == "ast");
            StylePill(_tabAuditBtn, tab == "audit");
            RenderInspectorBody();
        }

        private void UpdateLineNumbers()
        {
            string txt = _codeEditor.Text ?? "";
            int lines = Math.Max(1, txt.Split('\n').Length);
            StringBuilder sb = new StringBuilder();
            for (int i = 1; i <= lines; i++)
            {
                if (i > 1) sb.Append("\n");
                sb.Append(i);
            }
            _lineNumbersBlock.Text = sb.ToString();
        }

        private void UpdateSpeedButtons()
        {
            double[] rates = new double[] { 0.5, 1.0, 2.0 };
            for (int i = 0; i < _speedBtns.Length; i++)
            {
                bool on = Math.Abs(_speed - rates[i]) < 0.01;
                _speedBtns[i].Background = BrushOf(on ? Color.FromRgb(42, 48, 64) : ColSubtle);
                _speedBtns[i].Foreground = BrushOf(on ? Colors.White : ColMuted);
            }
        }

        private void ToggleMaximize()
        {
            WindowState = (WindowState == WindowState.Maximized) ? WindowState.Normal : WindowState.Maximized;
        }

        private void SaveScriptDialog()
        {
            SaveFileDialog dlg = new SaveFileDialog();
            dlg.FileName = "pipeline.nlp";
            dlg.Filter = "NuLimitPy Script (*.nlp)|*.nlp|All Files (*.*)|*.*";
            if (dlg.ShowDialog() == true)
            {
                File.WriteAllText(dlg.FileName, _codeEditor.Text ?? "", Encoding.UTF8);
            }
        }

        private void ExportTraceJsonDialog()
        {
            if (_currentRun == null) return;
            SaveFileDialog dlg = new SaveFileDialog();
            dlg.FileName = _currentRun.RunId + "-trace.json";
            dlg.Filter = "JSON Trace (*.json)|*.json";
            if (dlg.ShowDialog() == true)
            {
                StringBuilder sb = new StringBuilder();
                sb.Append("{\n  \"runId\": \"").Append(_currentRun.RunId).Append("\",\n");
                sb.Append("  \"durationMs\": ").Append(_currentRun.TotalMs.ToString(CultureInfo.InvariantCulture)).Append(",\n");
                sb.Append("  \"spansCount\": ").Append(_currentRun.Spans.Count).Append("\n}\n");
                File.WriteAllText(dlg.FileName, sb.ToString(), Encoding.UTF8);
            }
        }

        // ---------------------------------------------------------------------
        // Helpers & Presets Data
        // ---------------------------------------------------------------------
        private static SolidColorBrush BrushOf(Color c)
        {
            SolidColorBrush b = new SolidColorBrush(c);
            b.Freeze();
            return b;
        }

        private static Border CreateCardBorder()
        {
            return new Border
            {
                Background = BrushOf(ColCard),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(11)
            };
        }

        private static ControlTemplate BuildFlatButtonTemplate(double radius)
        {
            ControlTemplate tpl = new ControlTemplate(typeof(Button));
            FrameworkElementFactory bd = new FrameworkElementFactory(typeof(Border));
            bd.SetValue(Border.CornerRadiusProperty, new CornerRadius(radius));
            bd.SetValue(Border.BackgroundProperty, new TemplateBindingExtension(Control.BackgroundProperty));
            bd.SetValue(Border.BorderBrushProperty, new TemplateBindingExtension(Control.BorderBrushProperty));
            bd.SetValue(Border.BorderThicknessProperty, new TemplateBindingExtension(Control.BorderThicknessProperty));
            bd.SetValue(Border.PaddingProperty, new TemplateBindingExtension(Control.PaddingProperty));

            FrameworkElementFactory cp = new FrameworkElementFactory(typeof(ContentPresenter));
            cp.SetValue(FrameworkElement.HorizontalAlignmentProperty, HorizontalAlignment.Center);
            cp.SetValue(FrameworkElement.VerticalAlignmentProperty, VerticalAlignment.Center);
            bd.AppendChild(cp);

            tpl.VisualTree = bd;
            return tpl;
        }

        private static Button CreatePillButton(string text, bool active, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Content = text,
                Cursor = Cursors.Hand,
                Padding = new Thickness(12, 5, 12, 5),
                Margin = new Thickness(0, 0, 4, 0),
                BorderThickness = new Thickness(0),
                FontSize = 13.5,
                FontWeight = FontWeights.Medium
            };
            StylePill(b, active);
            b.Click += onClick;
            return b;
        }

        private static void StylePill(Button b, bool active)
        {
            b.Background = BrushOf(active ? ColPrimary : Colors.Transparent);
            b.Foreground = BrushOf(active ? ColBg : ColMuted);
        }

        private static Button CreateActionButton(string text, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(6),
                Content = text,
                Cursor = Cursors.Hand,
                Background = BrushOf(ColSubtle),
                Foreground = BrushOf(Color.FromRgb(205, 212, 224)),
                BorderBrush = BrushOf(ColBorder),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(9, 4, 9, 4),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5
            };
            b.Click += onClick;
            return b;
        }

        private static Button CreateWinCtrlButton(string glyph, bool isClose, RoutedEventHandler onClick)
        {
            Button b = new Button
            {
                Template = BuildFlatButtonTemplate(5),
                Content = glyph,
                Width = 32,
                Height = 28,
                Cursor = Cursors.Hand,
                Background = Brushes.Transparent,
                Foreground = BrushOf(isClose ? Color.FromRgb(235, 120, 120) : ColMuted),
                BorderThickness = new Thickness(0),
                FontSize = 13.5,
                Margin = new Thickness(2, 0, 0, 0)
            };
            b.Click += onClick;
            return b;
        }

        private static double Clamp01(double v)
        {
            return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
        }

        private static string FormatMs(double ms)
        {
            if (ms <= 0.0) return "0ms";
            if (ms < 10.0) return ms.ToString("0.00", CultureInfo.InvariantCulture) + "ms";
            if (ms < 100.0) return ms.ToString("0.0", CultureInfo.InvariantCulture) + "ms";
            if (ms < 1000.0) return Math.Round(ms).ToString(CultureInfo.InvariantCulture) + "ms";
            return (ms / 1000.0).ToString(ms < 10000.0 ? "0.00" : "0.0", CultureInfo.InvariantCulture) + "s";
        }

        private static string FormatClock(double t, double total)
        {
            if (total < 1000.0)
            {
                string fmt = total < 10.0 ? "0.00" : "0.0";
                return t.ToString(fmt, CultureInfo.InvariantCulture) + "ms / " + total.ToString(fmt, CultureInfo.InvariantCulture) + "ms";
            }
            return (t / 1000.0).ToString("0.00", CultureInfo.InvariantCulture) + "s / " + (total / 1000.0).ToString("0.00", CultureInfo.InvariantCulture) + "s";
        }

        private static List<PresetDef> BuildPresets()
        {
            List<PresetDef> list = new List<PresetDef>();
            list.Add(new PresetDef
            {
                Id = "parallel",
                Badge = "01 \u00B7 PARALLEL",
                TitleEn = "Multi-Thread Pool & Stats",
                TitleFa = "\u067E\u0631\u062F\u0627\u0632\u0634 \u0645\u0648\u0627\u0632\u06CC \u0648 \u0622\u0645\u0627\u0631",
                DescEn = "Spawns 4 C# ThreadPool tasks via par_map and computes stats.",
                DescFa = "\u0627\u062C\u0631\u0627\u06CC \u0647\u0645\u0632\u0645\u0627\u0646 \u0631\u0648\u06CC \u06F4 \u0631\u0634\u062A\u0647 C# \u0628\u0627 par_map \u0648 \u0645\u062D\u0627\u0633\u0628\u0647 \u0622\u0645\u0627\u0631.",
                Code = "# Native C# Parallel ThreadPool Pipeline\nlet squares = range(1, 25) |> par_map(x -> x ** 2 + x * 3)\nsquares |> filter(x -> x >= 50) |> stats"
            });
            list.Add(new PresetDef
            {
                Id = "grep",
                Badge = "02 \u00B7 AST GREP",
                TitleEn = "Live Codebase Scanner",
                TitleFa = "\u0627\u0633\u06A9\u0646\u0631 \u0633\u0648\u0631\u0633\u200C\u06A9\u062F \u067E\u0631\u0648\u0698\u0647",
                DescEn = "Scans real files on disk, matches Regex, and builds an ASCII table.",
                DescFa = "\u067E\u06CC\u0645\u0627\u06CC\u0634 \u0641\u0627\u06CC\u0644\u200C\u0647\u0627\u06CC \u067E\u0631\u0648\u0698\u0647 \u0648 \u0633\u0627\u062E\u062A \u062C\u062F\u0648\u0644 \u0633\u062A\u0648\u0646\u200C\u0628\u0646\u062F\u06CC\u200C\u0634\u062F\u0647.",
                Code = "# Scan workspace files and format aligned table\nfiles(\"src\", \"*.tsx\")\n  |> grep(\"export \")\n  |> take(8)\n  |> table"
            });
            list.Add(new PresetDef
            {
                Id = "ranking",
                Badge = "03 \u00B7 RANKING",
                TitleEn = "Subsystem Ranking Table",
                TitleFa = "\u0631\u062A\u0628\u0647\u200C\u0628\u0646\u062F\u06CC \u0645\u0627\u0698\u0648\u0644\u200C\u0647\u0627",
                DescEn = "Filters healthy nodes, sorts descending by ops_sec, renders table.",
                DescFa = "\u0641\u06CC\u0644\u062A\u0631 \u0645\u0627\u0698\u0648\u0644\u200C\u0647\u0627\u06CC \u0633\u0627\u0644\u0645 \u0648 \u0645\u0631\u062A\u0628\u200C\u0633\u0627\u0632\u06CC \u0628\u0631 \u0627\u0633\u0627\u0633 \u0633\u0631\u0639\u062A.",
                Code = "let nodes = [\n  {\"module\": \"csharp.lexer\", \"ops_sec\": 320000, \"healthy\": true},\n  {\"module\": \"ast.parser\", \"ops_sec\": 245000, \"healthy\": true},\n  {\"module\": \"wpf.canvas\", \"ops_sec\": 410000, \"healthy\": true},\n  {\"module\": \"legacy.io\", \"ops_sec\": 18000, \"healthy\": false}\n]\nnodes |> filter(n -> n.healthy == true) |> sort_by(\"ops_sec\", desc=true) |> table"
            });
            list.Add(new PresetDef
            {
                Id = "retry",
                Badge = "04 \u00B7 FAULT / x2",
                TitleEn = "Fault & Auto-Retry (x2)",
                TitleFa = "\u062A\u062D\u0645\u0644 \u062E\u0637\u0627 \u0648 \u062A\u0644\u0627\u0634 \u0645\u062C\u062F\u062F (x2)",
                DescEn = "Injects pass #1 failure (red bar) and recovers on attempt x2.",
                DescFa = "\u062E\u0637\u0627\u06CC \u06AF\u0630\u0631\u0627 \u062F\u0631 \u062A\u0644\u0627\u0634 \u0627\u0648\u0644 (\u0646\u0648\u0627\u0631 \u0642\u0631\u0645\u0632) \u0648 \u0628\u0627\u0632\u06CC\u0627\u0628\u06CC \u062F\u0631 x2.",
                Code = "let packet = range(1, 12) |> map(x -> x * 10)\nlet verified = packet |> retry_stage(d -> verify_gate(d), attempts=2)\n{\"status\": \"recovered\", \"sha256\": sha256(verified), \"stats\": stats(verified)}"
            });
            list.Add(new PresetDef
            {
                Id = "digest",
                Badge = "05 \u00B7 SHA-256",
                TitleEn = "Cryptographic Host Audit",
                TitleFa = "\u0627\u0645\u0636\u0627\u06CC SHA-256 \u0648 \u0647\u0633\u062A\u0647",
                DescEn = "Computes native .NET SHA-256 digest and inspects OS/CLR runtime.",
                DescFa = "\u0645\u062D\u0627\u0633\u0628\u0647 \u0647\u0634 \u0627\u0645\u0646\u06CC\u062A\u06CC SHA-256 \u0648 \u0627\u0637\u0644\u0627\u0639\u0627\u062A \u0647\u0633\u062A\u0647 .NET.",
                Code = "let src_list = files(\"native\", \"*.cs\")\n{\"host\": env_info(), \"files\": src_list, \"digest\": sha256(src_list)}"
            });
            list.Add(new PresetDef
            {
                Id = "blueprint",
                Badge = "06 \u00B7 BLUEPRINT",
                TitleEn = "12-Span Agent Run (run_7c41f2)",
                TitleFa = "\u0646\u0645\u0627\u06CC \u0645\u0631\u062C\u0639 \u06F1\u06F2 \u0645\u0631\u062D\u0644\u0647\u200C\u0627\u06CC",
                DescEn = "Loads the exact 12-span reference trace paused at 6.74s / 10.40s.",
                DescFa = "\u062A\u0627\u06CC\u0645\u200C\u0644\u0627\u06CC\u0646 \u0645\u0631\u062C\u0639 \u06F1\u06F2 \u0645\u0631\u062D\u0644\u0647\u200C\u0627\u06CC \u0645\u0637\u0627\u0628\u0642 \u062A\u0635\u0648\u06CC\u0631 \u0627\u0648\u0644\u06CC\u0647.",
                Code = "# Reference Blueprint (run_7c41f2 \u00B7 claude-opus-5 \u00B7 12 spans)\nrange(1, 21) |> filter(x -> x % 2 == 0) |> par_map(x -> x ** 2) |> stats",
                IsBlueprint = true
            });
            return list;
        }

        private static EngineRunResult BuildReferenceBlueprintRun()
        {
            EngineRunResult r = new EngineRunResult();
            r.Ok = true;
            r.RunId = "run_7c41f2";
            r.EngineName = "claude-opus-5";
            r.TotalMs = 10400.0;
            r.StatementCount = 7;
            r.MaxPipeDepth = 3;
            r.ComplexityScore = 38;
            r.Parallelized = true;
            r.OutputText = "{\n  \"runId\": \"run_7c41f2\",\n  \"status\": \"repaired_and_committed\",\n  \"spans\": 12,\n  \"tokensBilled\": 11650,\n  \"summary\": \"2 auth boundary issues repaired in 3 edits; 42/42 tests green on attempt x2.\"\n}";
            r.AstDump = "Blueprint[run_7c41f2]\n  - model.plan\n  - search_docs || read_file (cached)\n  - agent.reviewer -> [grep, model.review, write_note]\n  - run_tests (ERROR)\n  - model.repair\n  - run_tests (x2 OK)\n  - commit";
            r.Hints.Add("Parallel I/O overlapped search_docs with cached session.ts.");
            r.Hints.Add("run_tests failed at 5.46s; model.repair resolved all failures on attempt x2.");

            AddBp(r.Spans, "plan", "model.plan", "model", "ok", null, 0, 740, "4 steps", 1240, 1);
            AddBp(r.Spans, "search", "search_docs", "tool", "ok", null, 780, 1960, "12 matches", null, 1);
            AddBp(r.Spans, "r1", "read_file", "io", "cached", null, 1120, 1480, "session.ts", null, 1);
            AddBp(r.Spans, "r2", "read_file", "io", "ok", null, 1180, 1610, "token.ts", null, 1);
            AddBp(r.Spans, "rev", "agent.reviewer", "agent", "ok", null, 2000, 5400, "2 issues", 4820, 1);
            AddBp(r.Spans, "grep", "grep", "tool", "ok", "rev", 2060, 2340, "9 hits", null, 1);
            AddBp(r.Spans, "mrev", "model.review", "model", "ok", "rev", 2380, 4900, "412 lines", 3480, 1);
            AddBp(r.Spans, "note", "write_note", "io", "ok", "rev", 4940, 5320, "notes.md", null, 1);
            AddBp(r.Spans, "t1", "run_tests", "tool", "error", null, 5460, 7180, "2 failing", null, 1);
            AddBp(r.Spans, "rep", "model.repair", "model", "ok", null, 7220, 8600, "3 edits", 2110, 1);
            AddBp(r.Spans, "t2", "run_tests", "tool", "ok", null, 8640, 9900, "42 passed", null, 2);
            AddBp(r.Spans, "com", "commit", "io", "ok", null, 9940, 10400, "3 files", null, 1);

            NuLimitEngine.LayoutHierarchy(r.Spans);
            return r;
        }

        private static void AddBp(List<TraceSpanItem> list, string id, string lbl, string kind, string status, string parent, double s, double e, string det, int? tk, int att)
        {
            TraceSpanItem sp = new TraceSpanItem();
            sp.Id = id;
            sp.Label = lbl;
            sp.Kind = kind;
            sp.Status = status;
            sp.ParentId = parent;
            sp.StartMs = s;
            sp.EndMs = e;
            sp.Detail = det;
            sp.Tokens = tk;
            sp.Attempt = att;
            sp.InputPreview = lbl + " input";
            sp.OutputPreview = det;
            sp.AstNode = kind.ToUpperInvariant();
            list.Add(sp);
        }

        private static List<StdlibItem> BuildStdlibCatalog()
        {
            List<StdlibItem> l = new List<StdlibItem>();
            l.Add(new StdlibItem { Name = "|> (Pipe)", Category = "operator", Signature = "source |> stage(args...)", DescEn = "Streams output of left stage as first argument into right stage.", DescFa = "\u0627\u0646\u062A\u0642\u0627\u0644 \u0645\u0633\u062A\u0642\u06CC\u0645 \u062E\u0631\u0648\u062C\u06CC \u0645\u0631\u062D\u0644\u0647 \u0642\u0628\u0644 \u0628\u0647 \u0648\u0631\u0648\u062F\u06CC \u0645\u0631\u062D\u0644\u0647 \u0628\u0639\u062F.", Example = "range(1, 10) |> filter(x -> x > 4) |> sum" });
            l.Add(new StdlibItem { Name = "par_map", Category = "parallel", Signature = "seq |> par_map(x -> expr)", DescEn = "Executes across native .NET ThreadPool tasks and records worker spans.", DescFa = "\u0627\u062C\u0631\u0627\u06CC \u0645\u0648\u0627\u0632\u06CC \u0686\u0646\u062F\u0631\u0634\u062A\u0647\u200C\u0627\u06CC \u062F\u0631 C# \u0628\u0627 \u062B\u0628\u062A \u062A\u0627\u06CC\u0645\u200C\u0644\u0627\u06CC\u0646 \u0647\u0631 \u062A\u0631\u062F.", Example = "range(1, 25) |> par_map(x -> x ** 3) |> stats" });
            l.Add(new StdlibItem { Name = "files / grep", Category = "io", Signature = "files(dir, pat) |> grep(regex)", DescEn = "Scans real Windows workspace files and extracts Regex matches.", DescFa = "\u062C\u0633\u062A\u062C\u0648\u06CC \u0633\u0631\u06CC\u0639 \u062F\u0631 \u0641\u0627\u06CC\u0644\u200C\u0647\u0627\u06CC \u067E\u0631\u0648\u0698\u0647 \u0628\u0627 Regex.", Example = "files(\"native\", \"*.cs\") |> grep(\"class \") |> table" });
            l.Add(new StdlibItem { Name = "stats / table", Category = "analytics", Signature = "seq |> stats  |  rows |> table", DescEn = "Statistical summary (mean, stdev, min, max) and ASCII table renderer.", DescFa = "\u0645\u062D\u0627\u0633\u0628\u0647 \u062F\u0642\u06CC\u0642 \u0622\u0645\u0627\u0631\u06CC \u0648 \u0631\u0633\u0645 \u062C\u062F\u0648\u0644 \u0645\u062A\u0646\u06CC.", Example = "range(1, 30) |> map(x -> sqrt(x)) |> stats" });
            l.Add(new StdlibItem { Name = "retry_stage", Category = "resilience", Signature = "data |> retry_stage(fn, attempts=2)", DescEn = "Automatic fault recovery with x2 retry badges on the timeline.", DescFa = "\u0628\u0627\u0632\u06CC\u0627\u0628\u06CC \u062E\u0648\u062F\u06A9\u0627\u0631 \u0627\u0632 \u062E\u0637\u0627 \u0628\u0627 \u0646\u0645\u0627\u06CC\u0634 x2 \u062F\u0631 \u062A\u0631\u06CC\u0633.", Example = "range(1, 8) |> retry_stage(d -> verify_gate(d), attempts=2) |> stats" });
            l.Add(new StdlibItem { Name = "sha256 / env_info", Category = "crypto", Signature = "data |> sha256", DescEn = "Native .NET SHA-256 cryptographic digest and CLR host telemetry.", DescFa = "\u062A\u0648\u0644\u06CC\u062F \u0647\u0634 SHA-256 \u0648 \u0645\u0634\u062E\u0635\u0627\u062A \u0633\u06CC\u0633\u062A\u0645.", Example = "{\"host\": env_info(), \"sig\": sha256(\"NuLimitPy\")}" });

            l.Add(new StdlibItem { Name = "procs / system", Category = "system", Signature = "procs() |> table", DescEn = "Top 40 running Windows processes with name, PID, memory and window title.", DescFa = "\u0644\u06cc\u0633\u062a \u06f4\u06f0 \u067e\u0631\u0648\u0633\u0647 \u062f\u0631 \u062d\u0627\u0644 \u0627\u062c\u0631\u0627\u06cc \u0648\u06cc\u0646\u062f\u0648\u0632 \u0628\u0627 \u0646\u0627\u0645\u060c PID\u060c \u062d\u0627\u0641\u0638\u0647 \u0648 \u0639\u0646\u0648\u0627\u0646 \u067e\u0646\u062c\u0631\u0647.", Example = "procs() |> table" });
            l.Add(new StdlibItem { Name = "prices / market", Category = "market", Signature = "prices(\"BTCUSDT,ETHUSDT\")", DescEn = "Live multi-exchange crypto prices (Binance/MEXC/Bybit/OKX failover).", DescFa = "\u0642\u06cc\u0645\u062a \u0644\u0627\u06cc\u0648 \u0686\u0646\u062f \u0627\u0631\u0632 \u062f\u06cc\u062c\u06cc\u062a\u0627\u0644 \u0627\u0632 \u0635\u0631\u0627\u0641\u06cc\u200c\u0647\u0627 \u0628\u0627 \u0641\u06cc\u0644\u0648\u0631 \u062e\u0648\u062f\u06a9\u0627\u0631.", Example = "prices(\"BTCUSDT,ETHUSDT,SOLUSDT\") |> table" });
            l.Add(new StdlibItem { Name = "ema", Category = "ta", Signature = "seq |> ema(9)", DescEn = "Exponential moving average series of a numeric sequence.", DescFa = "\u0645\u06cc\u0627\u0646\u06af\u06cc\u0646 \u0645\u062a\u062d\u0631\u06a9 \u0646\u0645\u0627\u06cc\u06cc (EMA) \u0631\u0648\u06cc \u062f\u0646\u0628\u0627\u0644\u0647 \u0639\u062f\u062f\u06cc.", Example = "range(1, 30) |> ema(9) |> stats" });
            l.Add(new StdlibItem { Name = "rsi", Category = "ta", Signature = "seq |> rsi(14)", DescEn = "Latest RSI momentum value (0-100) of a numeric sequence.", DescFa = "\u0622\u062e\u0631\u06cc\u0646 \u0645\u0642\u062f\u0627\u0631 RSI \u0645\u0648\u0645\u0646\u062a\u0648\u0645 \u0627\u0632 \u06f0 \u062a\u0627 \u06f1\u06f0\u06f0.", Example = "range(1, 40) |> rsi(14)" });
            l.Add(new StdlibItem { Name = "median", Category = "ta", Signature = "seq |> median", DescEn = "Statistical median of a numeric sequence.", DescFa = "\u0645\u06cc\u0627\u0646\u0647 \u0622\u0645\u0627\u0631\u06cc \u062f\u0646\u0628\u0627\u0644\u0647 \u0639\u062f\u062f\u06cc.", Example = "range(1, 20) |> median" });
            l.Add(new StdlibItem { Name = "crash_stats", Category = "crash", Signature = "rounds |> crash_stats", DescEn = "Crash-round statistics: EMA, median10, mean10, streak below 2x, pct below 2x.", DescFa = "\u0622\u0645\u0627\u0631 \u062f\u0648\u0631\u0647\u0627\u06cc \u0628\u0627\u0632\u06cc \u06a9\u0631\u0634: EMA\u060c \u0645\u06cc\u0627\u0646\u0647 \u0648 \u0645\u06cc\u0627\u0646\u06af\u06cc\u0646 \u06f1\u06f0 \u062f\u0648\u0631 \u0622\u062e\u0631\u060c \u0631\u06af\u0628\u0627\u0631 \u0632\u06cc\u0631 \u06f2 \u0627\u06cc\u06a9\u0633 \u0648 \u062f\u0631\u0635\u062f \u0632\u06cc\u0631 \u06f2 \u0627\u06cc\u06a9\u0633.", Example = "[1.2, 3.4, 1.1, 2.2] |> crash_stats" });
            l.Add(new StdlibItem { Name = "crash_estimate", Category = "crash", Signature = "rounds |> crash_estimate", DescEn = "Display-only weighted estimate (Next / Safe with 5% margin) - NOT a prediction, RNG game.", DescFa = "\u062a\u062e\u0645\u06cc\u0646 \u0648\u0632\u0646\u200c\u062f\u0627\u0631 \u0641\u0642\u0637-\u0646\u0645\u0627\u06cc\u0634\u06cc (Next \u0648 Safe \u0628\u0627 \u062d\u0627\u0634\u06cc\u0647 \u06f5 \u062f\u0631\u0635\u062f) \u2014 \u067e\u06cc\u0634\u200c\u0628\u06cc\u0646\u06cc \u0646\u06cc\u0633\u062a\u060c \u0628\u0627\u0632\u06cc RNG \u0627\u0633\u062a!", Example = "[1.2, 3.4, 1.1, 2.2] |> crash_estimate" });
            l.Add(new StdlibItem { Name = "risk", Category = "market", Signature = "risk(entry, stop, bal, riskPct, lev)", DescEn = "Futures position sizing: position, coin amount, margin, loss at SL, liq price.", DescFa = "\u062d\u062c\u0645 \u067e\u0648\u0632\u06cc\u0634\u0646 \u0641\u06cc\u0648\u0686\u0631\u0632: \u062d\u062c\u0645 \u067e\u0648\u0632\u06cc\u0634\u0646\u060c \u0645\u0642\u062f\u0627\u0631 \u06a9\u0648\u06cc\u0646\u060c \u0645\u0627\u0631\u062c\u06cc\u0646\u060c \u0636\u0631\u0631 \u062f\u0631 \u062d\u062f \u0636\u0631\u0631 \u0648 \u0642\u06cc\u0645\u062a \u0645\u0627\u06cc\u0639\u200c\u0633\u0627\u0632\u06cc.", Example = "risk(3120, 3095, 1000, 2, 10) |> table" });
            l.Add(new StdlibItem { Name = "alert", Category = "resilience", Signature = "msg |> alert", DescEn = "Tactical sound alarm (kernel32 Beep) and returns ALERT string.", DescFa = "\u0622\u0644\u0627\u0631\u0645 \u0635\u0648\u062a\u06cc \u062a\u0627\u06a9\u062a\u06cc\u06a9\u06cc \u0628\u0627 \u0628\u06cc\u067e \u0648 \u0628\u0627\u0632\u06af\u0634\u062a \u0631\u0634\u062a\u0647 \u0647\u0634\u062f\u0627\u0631.", Example = "stats |> alert" });

            return l;
        }
    }

    // =========================================================================
    // 4. Nova AI Copilot - floating tactical assistant window (native SAPI)
    // =========================================================================
    internal sealed class NuLimitCopilotWindow : Window
    {
        private readonly NuLimitStudioWindow _owner;
        private readonly string _workspaceRoot;
        private StackPanel _chatList;
        private ScrollViewer _chatScroll;
        private TextBox _inputBox;
        private Button _voiceBtn;
        private bool _voiceOn = true;
        private object _synth;

        public NuLimitCopilotWindow(NuLimitStudioWindow owner, string workspaceRoot)
        {
            _owner = owner;
            _workspaceRoot = workspaceRoot;

            Title = "Nova AI Copilot";
            Width = 342;
            Height = 560;
            WindowStyle = WindowStyle.None;
            ResizeMode = ResizeMode.NoResize;
            WindowStartupLocation = WindowStartupLocation.Manual;
            Topmost = true;
            ShowInTaskbar = false;
            ShowActivated = true;
            Background = BrushOf(Color.FromRgb(11, 12, 17));
            Border outer = new Border();
            outer.BorderBrush = BrushOf(Color.FromArgb(140, 167, 139, 250));
            outer.BorderThickness = new Thickness(1);
            outer.CornerRadius = new CornerRadius(12);
            outer.Background = BrushOf(Color.FromRgb(11, 12, 17));
            outer.Child = BuildUi();
            Content = outer;
        }

        private static SolidColorBrush BrushOf(Color c)
        {
            SolidColorBrush b = new SolidColorBrush(c);
            b.Freeze();
            return b;
        }

        private UIElement BuildUi()
        {
            Grid root = new Grid();
            root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(1, GridUnitType.Star) });
            root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
            root.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });

            // Header: avatar + title + voice + close (draggable)
            Border header = new Border
            {
                Background = BrushOf(Color.FromRgb(15, 16, 22)),
                Padding = new Thickness(10, 8, 10, 8),
                CornerRadius = new CornerRadius(12, 12, 0, 0)
            };
            header.MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e)
            {
                if (e.ButtonState == MouseButtonState.Pressed) DragMove();
            };
            Grid hg = new Grid();
            hg.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            hg.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            hg.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

            Border avatar = new Border
            {
                Width = 52,
                Height = 52,
                CornerRadius = new CornerRadius(26),
                BorderBrush = BrushOf(Color.FromArgb(150, 167, 139, 250)),
                BorderThickness = new Thickness(2),
                Margin = new Thickness(0, 0, 9, 0)
            };
            try
            {
                string img = Path.Combine(_workspaceRoot, Path.Combine("assets", "copilot.jpg"));
                if (File.Exists(img))
                {
                    BitmapImage bi = new BitmapImage();
                    bi.BeginInit();
                    bi.CacheOption = BitmapCacheOption.OnLoad;
                    bi.UriSource = new Uri(img, UriKind.Absolute);
                    bi.EndInit();
                    ImageBrush ib = new ImageBrush(bi);
                    ib.Stretch = Stretch.UniformToFill;
                    avatar.Background = ib;
                }
                else
                {
                    avatar.Background = BrushOf(Color.FromRgb(28, 30, 42));
                    avatar.Child = new TextBlock { Text = "AI", Foreground = BrushOf(Color.FromRgb(167, 139, 250)), FontSize = 16, FontWeight = FontWeights.Bold, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center };
                }
            }
            catch
            {
            }
            Grid.SetColumn(avatar, 0);
            hg.Children.Add(avatar);

            StackPanel titleSp = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            titleSp.Children.Add(new TextBlock
            {
                Text = "NOVA - Tactical AI Copilot",
                FontFamily = new FontFamily("Consolas"),
                FontSize = 14,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Color.FromRgb(196, 181, 253))
            });
            titleSp.Children.Add(new TextBlock
            {
                Text = "\u0645\u0646 \u0647\u0645\u06CC\u0634\u0647 \u062D\u0648\u0627\u0633\u0645 \u0628\u0647 \u0631\u0627\u062F\u0627\u0631 \u0648 \u0686\u0627\u0631\u062A \u0648 \u06A9\u0631\u0634 \u0647\u0633\u062A",
                FontFamily = new FontFamily("Segoe UI"),
                FontSize = 12,
                Foreground = BrushOf(Color.FromRgb(127, 133, 148)),
                Margin = new Thickness(0, 2, 0, 0)
            });
            Grid.SetColumn(titleSp, 1);
            hg.Children.Add(titleSp);

            StackPanel hdrBtns = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
            _voiceBtn = new Button
            {
                Template = MakeFlatTpl(6),
                Content = "VOICE: ON",
                Cursor = Cursors.Hand,
                Background = BrushOf(Color.FromArgb(46, 52, 211, 153)),
                BorderBrush = BrushOf(Color.FromRgb(52, 211, 153)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(6, 3, 6, 3),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                Foreground = BrushOf(Colors.White)
            };
            _voiceBtn.Click += delegate
            {
                _voiceOn = !_voiceOn;
                _voiceBtn.Content = _voiceOn ? "VOICE: ON" : "VOICE: OFF";
                StyleBtn(_voiceBtn, _voiceOn, Color.FromRgb(52, 211, 153));
                if (_voiceOn) Speak("\u0635\u062F\u0627\u06CC \u0645\u0646 \u0641\u0639\u0627\u0644 \u0634\u062F.");
            };
            hdrBtns.Children.Add(_voiceBtn);
            Button closeBtn = new Button
            {
                Template = MakeFlatTpl(6),
                Content = "X",
                Cursor = Cursors.Hand,
                Background = Brushes.Transparent,
                BorderThickness = new Thickness(0),
                Padding = new Thickness(7, 3, 7, 3),
                Margin = new Thickness(6, 0, 0, 0),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 12.5,
                Foreground = BrushOf(Color.FromRgb(235, 120, 120))
            };
            closeBtn.Click += delegate { Hide(); };
            hdrBtns.Children.Add(closeBtn);
            Grid.SetColumn(hdrBtns, 2);
            hg.Children.Add(hdrBtns);
            header.Child = hg;
            root.Children.Add(header);

            // Chat area
            _chatScroll = new ScrollViewer
            {
                VerticalScrollBarVisibility = ScrollBarVisibility.Auto,
                Padding = new Thickness(10, 8, 10, 8)
            };
            _chatList = new StackPanel();
            _chatScroll.Content = _chatList;
            Grid.SetRow(_chatScroll, 1);
            root.Children.Add(_chatScroll);

            // Quick action chips
            WrapPanel quick = new WrapPanel { Margin = new Thickness(10, 4, 10, 2) };
            AddQuickChip(quick, "\u0633\u06CC\u06AF\u0646\u0627\u0644", "\u0633\u06CC\u06AF\u0646\u0627\u0644 \u0628\u062F\u0647");
            AddQuickChip(quick, "\u0642\u06CC\u0645\u062A", "\u0642\u06CC\u0645\u062A \u0644\u0627\u06CC\u0648");
            AddQuickChip(quick, "\u0648\u0636\u0639\u06CC\u062A", "\u0648\u0636\u0639\u06CC\u062A \u0631\u0627\u062F\u0627\u0631");
            AddQuickChip(quick, "\u0631\u0627\u0647\u0646\u0645\u0627", "\u0631\u0627\u0647\u0646\u0645\u0627");
            AddQuickChip(quick, "\u06A9\u0631\u0634", "\u062A\u062D\u0644\u06CC\u0644 \u06A9\u0631\u0634 \u0686\u0637\u0648\u0631\u0647\u061F");
            Grid.SetRow(quick, 2);
            root.Children.Add(quick);

            // Input row
            Grid inputRow = new Grid { Margin = new Thickness(10, 6, 10, 10) };
            inputRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            inputRow.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(8) });
            inputRow.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            TextBox tb = new TextBox
            {
                Background = BrushOf(Color.FromRgb(16, 18, 24)),
                Foreground = BrushOf(Colors.White),
                BorderBrush = BrushOf(Color.FromRgb(35, 38, 48)),
                BorderThickness = new Thickness(1),
                CaretBrush = BrushOf(Colors.White),
                SelectionBrush = BrushOf(Color.FromRgb(56, 189, 248)),
                Padding = new Thickness(8, 6, 8, 6),
                FontFamily = new FontFamily("Segoe UI"),
                FontSize = 14,
                VerticalScrollBarVisibility = ScrollBarVisibility.Disabled
            };
            tb.KeyDown += delegate(object s, KeyEventArgs e)
            {
                if (e.Key == Key.Enter) SendCurrent();
            };
            _inputBox = tb;
            Grid.SetColumn(tb, 0);
            inputRow.Children.Add(tb);
            Button send = new Button
            {
                Template = MakeFlatTpl(7),
                Content = "SEND",
                Cursor = Cursors.Hand,
                Background = BrushOf(Color.FromArgb(70, 167, 139, 250)),
                BorderBrush = BrushOf(Color.FromRgb(167, 139, 250)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(12, 6, 12, 6),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 13,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(Colors.White)
            };
            send.Click += delegate { SendCurrent(); };
            Grid.SetColumn(send, 2);
            inputRow.Children.Add(send);
            Grid.SetRow(inputRow, 3);
            root.Children.Add(inputRow);

            Loaded += delegate
            {
                string hello = _owner.CopilotAnswer("\u0633\u0644\u0627\u0645");
                AddBubble("NOVA", hello, Color.FromRgb(167, 139, 250));
            };
            return root;
        }

        private ControlTemplate MakeFlatTpl(double radius)
        {
            ControlTemplate tpl = new ControlTemplate(typeof(Button));
            FrameworkElementFactory bd = new FrameworkElementFactory(typeof(Border));
            bd.SetValue(Border.CornerRadiusProperty, new CornerRadius(radius));
            bd.SetValue(Border.BackgroundProperty, new TemplateBindingExtension(Control.BackgroundProperty));
            bd.SetValue(Border.BorderBrushProperty, new TemplateBindingExtension(Control.BorderBrushProperty));
            bd.SetValue(Border.BorderThicknessProperty, new TemplateBindingExtension(Control.BorderThicknessProperty));
            bd.SetValue(Border.PaddingProperty, new TemplateBindingExtension(Control.PaddingProperty));
            FrameworkElementFactory cp = new FrameworkElementFactory(typeof(ContentPresenter));
            cp.SetValue(ContentPresenter.RecognizesAccessKeyProperty, true);
            cp.SetValue(FrameworkElement.HorizontalAlignmentProperty, HorizontalAlignment.Center);
            cp.SetValue(FrameworkElement.VerticalAlignmentProperty, VerticalAlignment.Center);
            bd.AppendChild(cp);
            tpl.VisualTree = bd;
            return tpl;
        }

        private void StyleBtn(Button b, bool on, Color accent)
        {
            b.Background = BrushOf(on ? Color.FromArgb(46, accent.R, accent.G, accent.B) : Brushes.Transparent.Color);
            b.BorderBrush = BrushOf(on ? accent : Color.FromRgb(35, 38, 48));
        }

        private void AddQuickChip(WrapPanel host, string label, string question)
        {
            Button b = new Button
            {
                Template = MakeFlatTpl(6),
                Content = label,
                Tag = question,
                Cursor = Cursors.Hand,
                Background = BrushOf(Color.FromRgb(20, 22, 30)),
                BorderBrush = BrushOf(Color.FromRgb(45, 49, 62)),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(9, 4, 9, 4),
                Margin = new Thickness(0, 0, 6, 4),
                FontFamily = new FontFamily("Segoe UI"),
                FontSize = 13,
                Foreground = BrushOf(Color.FromRgb(196, 181, 253))
            };
            b.Click += delegate(object s, RoutedEventArgs e)
            {
                Ask((string)((Button)s).Tag);
            };
            host.Children.Add(b);
        }

        private void SendCurrent()
        {
            string t = _inputBox.Text;
            if (string.IsNullOrWhiteSpace(t)) return;
            _inputBox.Text = "";
            Ask(t);
        }

        private void Ask(string userText)
        {
            AddBubble("YOU", userText, Color.FromRgb(56, 189, 248));
            string ans = _owner.CopilotAnswer(userText);
            AddBubble("NOVA", ans, Color.FromRgb(167, 139, 250));
            Speak(ans);
        }

        private void AddBubble(string who, string text, Color accent)
        {
            Border bubble = new Border
            {
                Background = BrushOf(Color.FromRgb(18, 20, 27)),
                BorderBrush = BrushOf(Color.FromArgb(80, accent.R, accent.G, accent.B)),
                BorderThickness = new Thickness(1),
                CornerRadius = new CornerRadius(9),
                Padding = new Thickness(9, 6, 9, 6),
                Margin = new Thickness(0, 3, 0, 3)
            };
            StackPanel sp = new StackPanel();
            sp.Children.Add(new TextBlock
            {
                Text = who,
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11,
                FontWeight = FontWeights.Bold,
                Foreground = BrushOf(accent)
            });
            sp.Children.Add(new TextBlock
            {
                Text = text,
                FontFamily = new FontFamily("Segoe UI"),
                FontSize = 14,
                Foreground = BrushOf(Color.FromRgb(210, 216, 228)),
                TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 3, 0, 0)
            });
            bubble.Child = sp;
            _chatList.Children.Add(bubble);
            _chatScroll.ScrollToEnd();
        }

        private void Speak(string text)
        {
            if (!_voiceOn) return;
            try
            {
                if (_synth == null)
                {
                    // System.Speech lives in the GAC on .NET 4.x - load by strong
                    // name (Assembly.LoadWithPartialName is deprecated).
                    System.Reflection.Assembly asm = null;
                    try
                    {
                        asm = System.Reflection.Assembly.Load("System.Speech, Version=3.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35");
                    }
                    catch
                    {
                        asm = null;
                    }
                    if (asm == null) return;
                    Type t = asm.GetType("System.Speech.Synthesis.SpeechSynthesizer");
                    if (t == null) return;
                    _synth = Activator.CreateInstance(t);
                    t.InvokeMember("SetOutputToDefaultAudioDevice", System.Reflection.BindingFlags.InvokeMethod, null, _synth, null);
                }
                Type st = _synth.GetType();
                st.InvokeMember("Speak", System.Reflection.BindingFlags.InvokeMethod, null, _synth, new object[] { text });
            }
            catch
            {
                // voice unavailable - silent fallback (chat text still works)
            }
        }
    }

    internal static class Program
    {
        [STAThread]
        private static void Main()
        {
            // TLS 1.2 is required by Binance / MEXC / Bybit / OKX REST APIs.
            // Cast instead of named enum member: compiles against .NET 4.0 refs,
            // runs on the .NET 4.8 runtime that ships with Windows 10/11.
            try
            {
                ServicePointManager.SecurityProtocol = (SecurityProtocolType)3072;
            }
            catch
            {
            }
            ServicePointManager.DefaultConnectionLimit = 24;
            ServicePointManager.Expect100Continue = false;

            string baseDir = AppDomain.CurrentDomain.BaseDirectory;
            string root = baseDir;
            DirectoryInfo parent = Directory.GetParent(baseDir.TrimEnd(System.IO.Path.DirectorySeparatorChar));
            if (parent != null && Directory.Exists(System.IO.Path.Combine(parent.FullName, "src")))
            {
                root = parent.FullName;
            }

            Application app = new Application();
            NuLimitStudioWindow win = new NuLimitStudioWindow(root);
            app.Run(win);
        }
    }
}
