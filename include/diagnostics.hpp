#pragma once

#include <clang/AST/ASTContext.h>
#include <clang/Basic/SourceLocation.h>

#include <cstddef>
#include <map>
#include <set>
#include <string>
#include <vector>

struct RuleInfo
{
    int id;
    const char *group;
    const char *title;
};

const std::vector<RuleInfo> &allRules();
const RuleInfo *findRule(int id);

enum class OutputFormat
{
    Text,
    Json
};

class DiagnosticReporter
{
public:
    static DiagnosticReporter &instance();

    void setFormat(OutputFormat f) { format_ = f; }
    OutputFormat format() const { return format_; }

    void setIncludeHeaders(bool v) { includeHeaders_ = v; }

    void setColorEnabled(bool enabled) { color_ = enabled; }
    bool colorEnabled() const { return color_; }

    void setEnabledRules(std::set<int> rules) { enabled_ = std::move(rules); }
    bool isRuleEnabled(int ruleId) const;

    void report(int ruleId,
                clang::SourceLocation caretLoc,
                clang::SourceRange range,
                const std::string &message,
                clang::ASTContext &context);

    void flush();
    void printSummary() const;
    void printJson() const;
    std::size_t totalWarnings() const { return total_; }

private:
    struct Diagnostic
    {
        int rule;
        std::string file;
        unsigned line;
        unsigned column;
        std::string lineText;
        unsigned rangeBegin;
        unsigned rangeEnd;
        unsigned caret;
        std::string message;
        unsigned startLine, startColumn, endLine, endColumn;
    };

    void print(const Diagnostic &d) const;
    std::string paint(const char *code, const std::string &text) const;

    OutputFormat format_ = OutputFormat::Text;
    bool includeHeaders_ = false;
    bool color_ = true;
    std::set<int> enabled_;
    std::vector<Diagnostic> pending_;
    std::vector<Diagnostic> printed_;
    std::map<int, std::size_t> perRule_;
    std::set<std::string> files_;
    std::size_t total_ = 0;
};