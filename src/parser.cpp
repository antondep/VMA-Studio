#include "parser.hpp"
#include "diagnostics.hpp"
#include "rules/rule501.hpp"
#include "rules/rule502.hpp"
#include "rules/rule517.hpp"
#include "rules/rule523.hpp"
#include "rules/rule560.hpp"
#include "rules/rule570.hpp"
#include "rules/rule593.hpp"
#include "rules/rule606.hpp"

#include <clang/Tooling/ArgumentsAdjusters.h>
#include <clang/Tooling/CommonOptionsParser.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Process.h>

#include <cstdlib>
#include <iostream>

using namespace clang::tooling;
using namespace llvm;

// ───────────────────────────── CLI options ─────────────────────────────
static cl::OptionCategory AnalyzerCategory("Custom Static Analyzer Options");

static cl::opt<std::string> RulesOpt(
    "rules",
    cl::desc("Comma-separated list of rules to run, e.g. --rules=501,517 (default: all)"),
    cl::value_desc("ids"), cl::cat(AnalyzerCategory));

static cl::opt<OutputFormat> Format(
    "format", cl::desc("Output format"),
    cl::values(clEnumValN(OutputFormat::Text, "text", "Human-readable, clang-style (default)"),
               clEnumValN(OutputFormat::Json, "json", "JSON array, for editor integrations")),
    cl::init(OutputFormat::Text), cl::cat(AnalyzerCategory));

static cl::opt<bool> NoColor(
    "no-color", cl::desc("Disable colored output (also respects NO_COLOR env variable)"),
    cl::cat(AnalyzerCategory));

static cl::opt<bool> NoSummary(
    "no-summary", cl::desc("Do not print the per-rule summary at the end"),
    cl::cat(AnalyzerCategory));

static cl::opt<bool> IncludeHeaders(
    "include-headers",
    cl::desc("Also report issues found in included headers (default: only the checked file)"),
    cl::cat(AnalyzerCategory));

static cl::opt<bool> ListRules(
    "list-rules", cl::desc("Print all available rules and exit"),
    cl::cat(AnalyzerCategory));

static cl::opt<bool> CompilerWarnings(
    "compiler-warnings", cl::desc("Also show Clang's own compiler warnings (hidden by default)"),
    cl::cat(AnalyzerCategory));

static cl::extrahelp CommonHelp(CommonOptionsParser::HelpMessage);
static cl::extrahelp MoreHelp(
    "\nExamples:\n"
    "  analyzer main.cpp --\n"
    "  analyzer --rules=501,517 main.cpp -- -std=c++20\n"
    "  analyzer -p build src/foo.cpp          (use compile_commands.json)\n"
    "  analyzer --format=json main.cpp --     (machine-readable output)\n"
    "\nExit codes: 0 = no issues, 1 = issues found, 2 = usage/compilation error\n");

// ───────────────────────────── AST visitor ─────────────────────────────
// Фільтрація за --rules відбувається в DiagnosticReporter, але щоб не робити
// зайвої роботи, вимкнені правила взагалі не запускаємо.
#define RUN_RULE(id, call)                                         \
    if (DiagnosticReporter::instance().isRuleEnabled(id))          \
    {                                                              \
        call;                                                      \
    }

bool ASTVisitor::VisitBinaryOperator(clang::BinaryOperator *op)
{
    RUN_RULE(501, rule501::check(op, context_));
    RUN_RULE(502, rule502::check(op, context_));
    RUN_RULE(570, rule570::check(op, context_));
    RUN_RULE(606, rule606::check(op, context_));
    return true;
}

bool ASTVisitor::VisitIfStmt(clang::IfStmt *stmt)
{
    RUN_RULE(517, rule517::check(stmt, context_));
    RUN_RULE(523, rule523::check(stmt, context_));
    RUN_RULE(560, rule560::check(stmt, context_));
    RUN_RULE(593, rule593::check(stmt, context_));
    return true;
}

// ───────────────────────────── helpers ─────────────────────────────
static bool parseRules(const std::string &text, std::set<int> &out)
{
    SmallVector<StringRef, 16> parts;
    StringRef(text).split(parts, ',', -1, /*KeepEmpty=*/false);

    for (StringRef part : parts)
    {
        part = part.trim();
        part.consume_front("V"); // дозволяємо і "V501"
        int id = 0;
        if (part.getAsInteger(10, id) || !findRule(id))
        {
            llvm::errs() << "error: unknown rule '" << part << "'. Use --list-rules to see available rules.\n";
            return false;
        }
        out.insert(id);
    }
    return true;
}

static void printRules()
{
    std::cout << "Available rules:\n";
    for (const auto &r : allRules())
        std::cout << "  " << r.id << "  " << r.title << "\n";
}

// ───────────────────────────── main ─────────────────────────────
int main(int argc, const char **argv)
{
    auto expectedParser = CommonOptionsParser::create(argc, argv, AnalyzerCategory, cl::ZeroOrMore);
    if (!expectedParser)
    {
        llvm::errs() << expectedParser.takeError();
        return 2;
    }

    if (ListRules)
    {
        printRules();
        return 0;
    }

    CommonOptionsParser &optionsParser = expectedParser.get();
    if (optionsParser.getSourcePathList().empty())
    {
        llvm::errs() << "error: no input files. Usage: analyzer [options] <file>... -- [compiler args]\n"
                     << "Run 'analyzer --help' for more information.\n";
        return 2;
    }

    auto &reporter = DiagnosticReporter::instance();

    bool json = Format == OutputFormat::Json;
    bool color = !json && !NoColor && std::getenv("NO_COLOR") == nullptr &&
                 llvm::sys::Process::StandardOutIsDisplayed();
    reporter.setColorEnabled(color);
    reporter.setFormat(Format);
    reporter.setIncludeHeaders(IncludeHeaders);

    if (!RulesOpt.empty())
    {
        std::set<int> rules;
        if (!parseRules(RulesOpt, rules))
            return 2;
        reporter.setEnabledRules(std::move(rules));
    }

    ClangTool tool(optionsParser.getCompilations(), optionsParser.getSourcePathList());

    // Щоб знаходились стандартні заголовки (stddef.h тощо) незалежно від того,
    // де лежить бінарник аналізатора.
#ifdef ANALYZER_CLANG_RESOURCE_DIR
    tool.appendArgumentsAdjuster(getInsertArgumentAdjuster(
        "-resource-dir=" ANALYZER_CLANG_RESOURCE_DIR, ArgumentInsertPosition::END));
#endif

    // Власні попередження Clang дублюють наші (напр. -Wparentheses), тому за
    // замовчуванням ховаємо їх. Помилки компіляції все одно показуються.
    if (!CompilerWarnings)
        tool.appendArgumentsAdjuster(getInsertArgumentAdjuster("-w", ArgumentInsertPosition::END));

    if (!color)
        tool.appendArgumentsAdjuster(
            getInsertArgumentAdjuster("-fno-color-diagnostics", ArgumentInsertPosition::END));

    int rc = tool.run(newFrontendActionFactory<AnalyzerFrontendAction>().get());

    if (json)
        reporter.printJson();
    else if (!NoSummary)
        reporter.printSummary();

    if (rc != 0)
        return 2;
    return reporter.totalWarnings() > 0 ? 1 : 0;
}