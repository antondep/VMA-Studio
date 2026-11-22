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
    const char *title;
};

// Реєстр усіх правил аналізатора (для --rules, --list-rules і підсумку).
const std::vector<RuleInfo> &allRules();
const RuleInfo *findRule(int id);

enum class OutputFormat
{
    Text, // людський вивід у стилі clang з ^~~~
    Json  // машинний вивід для інтеграції з редакторами (VS Code)
};

class DiagnosticReporter
{
public:
    static DiagnosticReporter &instance();

    void setFormat(OutputFormat f) { format_ = f; }

    // false (за замовчуванням) – попередження лише у файлі, що перевіряється,
    // а не в підключених заголовках (бібліотеки, LLVM тощо).
    void setIncludeHeaders(bool v) { includeHeaders_ = v; }
    OutputFormat format() const { return format_; }

    void setColorEnabled(bool enabled) { color_ = enabled; }
    bool colorEnabled() const { return color_; }

    // Порожня множина = всі правила увімкнені.
    void setEnabledRules(std::set<int> rules) { enabled_ = std::move(rules); }
    bool isRuleEnabled(int ruleId) const;

    // caretLoc  – точка, куди ставиться '^' (зазвичай оператор);
    // range     – фрагмент коду, що підкреслюється '~' та підсвічується.
    void report(int ruleId,
                clang::SourceLocation caretLoc,
                clang::SourceRange range,
                const std::string &message,
                clang::ASTContext &context);

    // Друкує накопичені попередження (відсортовані, без дублікатів).
    void flush();

    void printSummary() const;

    // Для --format=json: друкує масив усіх попереджень одним JSON-документом.
    void printJson() const;
    std::size_t totalWarnings() const { return total_; }

private:
    struct Diagnostic
    {
        int rule;
        std::string file;
        unsigned line;
        unsigned column;
        std::string lineText; // рядок коду без '\n'
        unsigned rangeBegin;  // зміщення (байти) в межах lineText
        unsigned rangeEnd;    // не включно
        unsigned caret;       // зміщення '^' в межах lineText
        std::string message;

        // Повний діапазон фрагмента (може займати кілька рядків), 1-based,
        // колонки в байтах UTF-8, endColumn – не включно.
        unsigned startLine, startColumn, endLine, endColumn;
    };

    void print(const Diagnostic &d) const;
    std::string paint(const char *code, const std::string &text) const;

    OutputFormat format_ = OutputFormat::Text;
    bool includeHeaders_ = false;
    bool color_ = true;
    std::set<int> enabled_;
    std::vector<Diagnostic> pending_;
    std::vector<Diagnostic> printed_; // для JSON
    std::map<int, std::size_t> perRule_;
    std::set<std::string> files_;
    std::size_t total_ = 0;
};