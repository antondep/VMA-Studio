#include "parser.hpp"
#include "diagnostics.hpp"
#include "rules.hpp"

#include <clang/Tooling/ArgumentsAdjusters.h>
#include <clang/Tooling/CommonOptionsParser.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/Support/CommandLine.h>
#include <llvm/Support/Process.h>

#include <cstdlib>
#include <iostream>

using namespace clang::tooling;
using namespace llvm;

static cl::OptionCategory AnalyzerCategory("Custom Static Analyzer Options");

static cl::opt<std::string> RulesOpt(
    "rules",
    cl::desc("Comma-separated list of rules to run, e.g. --rules=501,517 (default: all)"),
    cl::value_desc("ids"), cl::cat(AnalyzerCategory));

static cl::opt<std::string> SupRulesOpt(
    "sup-rules",
    cl::desc("Comma-separated list of rules not to run, e.g. --sup-rules=501,517 (default: nona)"),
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
    "  analyzer --sup-rules=517 main.cpp (to suppress some rules checking)\n"
    "  analyzer -p build src/foo.cpp          (use compile_commands.json)\n"
    "  analyzer --format=json main.cpp --     (machine-readable output)\n"
    "\nExit codes: 0 = no issues, 1 = issues found, 2 = usage/compilation error\n");

bool ASTVisitor::VisitBinaryOperator(clang::BinaryOperator *op)
{
    rules::onBinaryOperator(op, *context_);
    return true;
}

bool ASTVisitor::VisitImplicitCastExpr(clang::ImplicitCastExpr *cast)
{
    rules::onImplicitCast(cast, *context_);
    return true;
}

bool ASTVisitor::VisitIfStmt(clang::IfStmt *stmt)
{
    rules::onIf(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitForStmt(clang::ForStmt *stmt)
{
    rules::onFor(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitWhileStmt(clang::WhileStmt *stmt)
{
    rules::onWhile(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitSwitchStmt(clang::SwitchStmt *stmt)
{
    rules::onSwitch(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitArraySubscriptExpr(clang::ArraySubscriptExpr *e)
{
    rules::onArraySubscript(e, *context_);
    return true;
}

bool ASTVisitor::VisitCompoundStmt(clang::CompoundStmt *block)
{
    rules::onBlock(block, *context_);
    return true;
}

bool ASTVisitor::VisitCallExpr(clang::CallExpr *call)
{
    rules::onCall(call, *context_);
    return true;
}

bool ASTVisitor::VisitCXXDeleteExpr(clang::CXXDeleteExpr *del)
{
    rules::onDelete(del, *context_);
    return true;
}

bool ASTVisitor::VisitVarDecl(clang::VarDecl *var)
{
    rules::onVarDecl(var, *context_);
    return true;
}

bool ASTVisitor::VisitFunctionDecl(clang::FunctionDecl *fn)
{
    rules::onFunction(fn, *context_);
    return true;
}

bool ASTVisitor::TraverseFunctionDecl(clang::FunctionDecl *fn)
{
    clang::FunctionDecl *prev = currentFunction_;
    currentFunction_ = fn;
    bool res = RecursiveASTVisitor::TraverseFunctionDecl(fn);
    currentFunction_ = prev;
    return res;
}

bool ASTVisitor::TraverseCXXDestructorDecl(clang::CXXDestructorDecl *dtor)
{
    clang::FunctionDecl *prev = currentFunction_;
    currentFunction_ = dtor;
    bool res = RecursiveASTVisitor::TraverseCXXDestructorDecl(dtor);
    currentFunction_ = prev;
    return res;
}

bool ASTVisitor::VisitCXXTryStmt(clang::CXXTryStmt *stmt)
{
    rules::onTry(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitCXXCatchStmt(clang::CXXCatchStmt *stmt)
{
    rules::onCatch(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitCXXThrowExpr(clang::CXXThrowExpr *expr)
{
    rules::onThrow(expr, currentFunction_, *context_);
    return true;
}

bool ASTVisitor::VisitCXXForRangeStmt(clang::CXXForRangeStmt *stmt)
{
    rules::onRangeFor(stmt, *context_);
    return true;
}

bool ASTVisitor::VisitCStyleCastExpr(clang::CStyleCastExpr *cast)
{
    rules::onCStyleCast(cast, *context_);
    return true;
}

static bool parseRules(const std::string &text, std::set<int> &out)
{
    SmallVector<StringRef, 16> parts;
    StringRef(text).split(parts, ',', -1, false);

    for (StringRef part : parts)
    {
        part = part.trim();
        part.consume_front("V");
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
    std::string group;
    for (const auto &r : allRules())
    {
        if (group != r.group)
        {
            group = r.group;
            std::cout << "\n  [" << group << "]\n";
        }
        std::cout << "  " << r.id << "  " << r.title << "\n";
    }
}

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

    if (!SupRulesOpt.empty() && !RulesOpt.empty()) {
        std::cerr << "Can't specify both enable and disable rules\n";
        return 1;
    }

    if (!SupRulesOpt.empty()) {
        std::set<int> sup_rules;
        if (!parseRules(SupRulesOpt, sup_rules)) {
            return 2;
        }
        std::set<int> enable_rules;
        for (auto& el: allRules()) {
            if (sup_rules.find(el.id) != sup_rules.end()) {
                continue;
            }
            enable_rules.emplace(el.id);
        }
        reporter.setEnabledRules(std::move(enable_rules));
    }

    if (!RulesOpt.empty())
    {
        std::set<int> rules;
        if (!parseRules(RulesOpt, rules))
            return 2;
        reporter.setEnabledRules(std::move(rules));
    }

    ClangTool tool(optionsParser.getCompilations(), optionsParser.getSourcePathList());

#ifdef ANALYZER_CLANG_RESOURCE_DIR
    tool.appendArgumentsAdjuster(getInsertArgumentAdjuster(
        "-resource-dir=" ANALYZER_CLANG_RESOURCE_DIR, ArgumentInsertPosition::END));
#endif

    if (!CompilerWarnings)
        tool.appendArgumentsAdjuster(getInsertArgumentAdjuster("-w", ArgumentInsertPosition::END));

    if (!color)
        tool.appendArgumentsAdjuster(
            getInsertArgumentAdjuster("-fno-color-diagnostics", ArgumentInsertPosition::END));

    int rc = tool.run(newFrontendActionFactory<AnalyzerFrontendAction>().get());

    reporter.flush();

    if (json)
        reporter.printJson();
    else if (!NoSummary)
        reporter.printSummary();

    if (rc != 0)
        return 2;
    return reporter.totalWarnings() > 0 ? 1 : 0;
}