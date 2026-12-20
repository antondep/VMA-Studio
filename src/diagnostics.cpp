#include "diagnostics.hpp"

#include <clang/Basic/SourceManager.h>
#include <clang/Lex/Lexer.h>
#include <llvm/Support/FormatVariadic.h>
#include <llvm/Support/JSON.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <iostream>
#include <tuple>

namespace
{
    constexpr const char *kReset = "\033[0m";
    constexpr const char *kBold = "\033[1m";
    constexpr const char *kWarn = "\033[1;35m";
    constexpr const char *kHighlight = "\033[1;4;31m";
    constexpr const char *kCaret = "\033[1;32m";
    constexpr const char *kDim = "\033[2m";
    constexpr const char *kOk = "\033[1;32m";
    constexpr unsigned kTabWidth = 4;

    std::vector<unsigned> displayColumns(const std::string &line)
    {
        std::vector<unsigned> cols(line.size() + 1, 0);
        unsigned col = 0;
        for (std::size_t i = 0; i < line.size(); ++i)
        {
            cols[i] = col;
            unsigned char ch = static_cast<unsigned char>(line[i]);
            if (ch == '\t')
                col += kTabWidth - (col % kTabWidth);
            else if ((ch & 0xC0) != 0x80)
                ++col;
        }
        cols[line.size()] = col;
        return cols;
    }
}

const std::vector<RuleInfo> &allRules()
{
    static const std::vector<RuleInfo> rules = {
        {501, "expressions", "Identical sub-expressions on both sides of an operator"},
        {514, "expressions", "sizeof of a pointer divided by another value"},
        {547, "expressions", "Expression is always true/false"},
        {557, "expressions", "Constant array index out of bounds"},
        {570, "expressions", "Variable is assigned to itself"},
        {609, "expressions", "Division by zero"},
        {610, "expressions", "Shift by a negative amount or by the full bit width"},
        {634, "expressions", "Suspicious precedence of bitwise and comparison operators"},
        {636, "expressions", "Integer division converted to floating point"},
        {517, "conditions", "Identical conditions in 'if' / 'else if' chain"},
        {523, "conditions", "'then' branch is equivalent to 'else' branch"},
        {529, "conditions", "Odd semicolon after 'if' / 'for' / 'while'"},
        {560, "conditions", "Part of conditional expression is always true/false"},
        {593, "conditions", "Assignment used as a condition"},
        {533, "loops", "Loop condition checks one variable while increment another"},
        {534, "loops", "Incorrect termination condition direction in loop"},
        {612, "loops", "Unconditional 'break' / 'return' at the end of a loop body"},
        {621, "loops", "Useless comparison of unsigned variable with zero in loop"},
        {654, "loops", "Loop condition is always false on the first iteration"},
        {622, "switch", "Statement before the first 'case' is never executed"},
        {796, "switch", "Possibly missing 'break' in 'switch'"},
        {519, "statements", "Variable is assigned twice in a row"},
        {530, "statements", "Result of 'empty()' / 'std::remove()' is not used"},
        {607, "statements", "Expression result is not used"},
        {575, "memory", "memset is called with size 0"},
        {579, "memory", "sizeof of a pointer used as a buffer size"},
        {611, "memory", "Mismatched 'new[]' / 'delete' or 'new' / 'delete[]'"},
        {573, "declarations", "Variable is used in its own initialization"},
        {591, "declarations", "Non-void function has no 'return'"},
        {763, "declarations", "Parameter is overwritten before it is used"},
        {509, "exceptions", "'throw' inside a destructor or 'noexcept' function"},
        {746, "exceptions", "Exception object caught by value instead of const reference"},
        {903, "exceptions", "Empty 'catch' block"},
        {904, "exceptions", "Unreachable or shadowed 'catch' handler"},
        {783, "containers", "Container modified inside range-based 'for' loop"},
        {815, "containers", "Use 'empty()' instead of comparing 'size()' with 0"},
        {905, "containers", "Use '\\n' instead of 'std::endl' inside a loop"},
        {906, "containers", "Use member '.find()' instead of 'std::find()' on associative container"},
        {550, "types", "Direct equality comparison on floating-point values"},
        {555, "types", "Comparison between signed and unsigned integer types"},
        {901, "types", "Implicit narrowing conversion may lose precision or truncate"},
        {902, "types", "C-style cast used instead of C++ named cast"},
    };
    return rules;
}

const RuleInfo *findRule(int id)
{
    for (const auto &r : allRules())
        if (r.id == id)
            return &r;
    return nullptr;
}

DiagnosticReporter &DiagnosticReporter::instance()
{
    static DiagnosticReporter reporter;
    return reporter;
}

bool DiagnosticReporter::isRuleEnabled(int ruleId) const
{
    return enabled_.empty() || enabled_.count(ruleId) > 0;
}

std::string DiagnosticReporter::paint(const char *code, const std::string &text) const
{
    if (!color_ || text.empty())
        return text;
    return std::string(code) + text + kReset;
}

void DiagnosticReporter::report(int ruleId,
                                clang::SourceLocation caretLoc,
                                clang::SourceRange range,
                                const std::string &message,
                                clang::ASTContext &context)
{
    if (!isRuleEnabled(ruleId))
        return;

    const clang::SourceManager &sm = context.getSourceManager();
    const clang::LangOptions &lo = context.getLangOpts();

    clang::SourceLocation caret = sm.getFileLoc(caretLoc);
    if (caret.isInvalid() || sm.isInSystemHeader(caret))
        return;

    clang::FileID fid;
    unsigned caretOff = 0;
    std::tie(fid, caretOff) = sm.getDecomposedLoc(caret);

    if (!includeHeaders_ && fid != sm.getMainFileID())
        return;

    bool invalid = false;
    llvm::StringRef buf = sm.getBufferData(fid, &invalid);
    if (invalid || caretOff > buf.size())
        return;

    unsigned lineStart = caretOff;
    while (lineStart > 0 && buf[lineStart - 1] != '\n' && buf[lineStart - 1] != '\r')
        --lineStart;
    unsigned lineEnd = caretOff;
    while (lineEnd < buf.size() && buf[lineEnd] != '\n' && buf[lineEnd] != '\r')
        ++lineEnd;

    unsigned firstNonSpace = lineStart;
    while (firstNonSpace < lineEnd && (buf[firstNonSpace] == ' ' || buf[firstNonSpace] == '\t'))
        ++firstNonSpace;

    unsigned caretLen = clang::Lexer::MeasureTokenLength(caret, sm, lo);
    if (caretLen == 0)
        caretLen = 1;

    unsigned rb = caretOff;
    unsigned re = std::min(caretOff + caretLen, lineEnd);

    if (range.isValid())
    {
        clang::SourceLocation b = sm.getFileLoc(range.getBegin());
        clang::SourceLocation e = sm.getFileLoc(range.getEnd());

        if (b.isValid() && sm.getFileID(b) == fid)
        {
            unsigned bo = sm.getFileOffset(b);
            rb = bo < lineStart ? firstNonSpace : std::min(bo, rb);
        }
        if (e.isValid())
        {
            if (sm.getFileID(e) != fid)
            {
                re = lineEnd;
            }
            else
            {
                unsigned eo = sm.getFileOffset(e) + clang::Lexer::MeasureTokenLength(e, sm, lo);
                re = eo > lineEnd ? lineEnd : std::max(eo, re);
            }
        }
    }

    unsigned fullBegin = caretOff;
    unsigned fullEnd = std::min<unsigned>(caretOff + caretLen, buf.size());
    if (range.isValid())
    {
        clang::SourceLocation b = sm.getFileLoc(range.getBegin());
        clang::SourceLocation e = sm.getFileLoc(range.getEnd());
        if (b.isValid() && sm.getFileID(b) == fid)
            fullBegin = std::min(fullBegin, sm.getFileOffset(b));
        if (e.isValid() && sm.getFileID(e) == fid)
            fullEnd = std::max(fullEnd, std::min<unsigned>(
                                            sm.getFileOffset(e) + clang::Lexer::MeasureTokenLength(e, sm, lo), buf.size()));
    }

    while (re > rb + 1 && (buf[re - 1] == ' ' || buf[re - 1] == '\t'))
        --re;

    Diagnostic d;
    d.rule = ruleId;
    d.file = sm.getFilename(caret).str();
    d.line = sm.getLineNumber(fid, caretOff);
    d.column = caretOff - lineStart + 1;
    d.lineText = buf.substr(lineStart, lineEnd - lineStart).str();
    d.rangeBegin = rb - lineStart;
    d.rangeEnd = re - lineStart;
    d.caret = caretOff - lineStart;
    d.message = message;
    d.startLine = sm.getLineNumber(fid, fullBegin);
    d.startColumn = sm.getColumnNumber(fid, fullBegin);
    d.endLine = sm.getLineNumber(fid, fullEnd);
    d.endColumn = sm.getColumnNumber(fid, fullEnd);

    pending_.push_back(std::move(d));
}

void DiagnosticReporter::print(const Diagnostic &d) const
{
    std::cout << paint(kBold, d.file + ":" + std::to_string(d.line) + ":" + std::to_string(d.column) + ":")
              << " " << paint(kWarn, "warning:")
              << " " << paint(kBold, d.message + " [" + std::to_string(d.rule) + "]") << "\n";

    std::vector<unsigned> cols = displayColumns(d.lineText);

    std::string lineNo = std::to_string(d.line);
    std::string gutterPad(std::max<std::size_t>(lineNo.size(), 4), ' ');
    std::string lineNoPadded = std::string(gutterPad.size() - lineNo.size(), ' ') + lineNo;

    unsigned hb = cols[std::min<std::size_t>(d.rangeBegin, d.lineText.size())];
    unsigned he = cols[std::min<std::size_t>(d.rangeEnd, d.lineText.size())];
    unsigned hc = cols[std::min<std::size_t>(d.caret, d.lineText.size())];

    std::string before, middle, after;
    for (std::size_t i = 0; i < d.lineText.size(); ++i)
    {
        std::string &seg = i < d.rangeBegin ? before : (i < d.rangeEnd ? middle : after);
        if (d.lineText[i] == '\t')
            seg.append(cols[i + 1] - cols[i], ' ');
        else
            seg.push_back(d.lineText[i]);
    }

    std::cout << paint(kDim, " " + lineNoPadded + " | ")
              << before << paint(kHighlight, middle) << after << "\n";

    std::string marker;
    for (unsigned c = hb; c < std::max(he, hc + 1); ++c)
        marker.push_back(c == hc ? '^' : '~');

    std::cout << paint(kDim, " " + gutterPad + " | ")
              << std::string(hb, ' ') << paint(kCaret, marker) << "\n";
}

void DiagnosticReporter::flush()
{
    std::sort(pending_.begin(), pending_.end(), [](const Diagnostic &a, const Diagnostic &b)
              { return std::tie(a.file, a.line, a.column, a.rule) < std::tie(b.file, b.line, b.column, b.rule); });
    pending_.erase(std::unique(pending_.begin(), pending_.end(),
                               [](const Diagnostic &a, const Diagnostic &b)
                               {
                                   return a.file == b.file && a.line == b.line &&
                                          a.column == b.column && a.rule == b.rule;
                               }),
                   pending_.end());

    for (const auto &d : pending_)
    {
        if (format_ == OutputFormat::Json)
        {
            printed_.push_back(d);
        }
        else
        {
            print(d);
            std::cout << "\n";
        }
        ++perRule_[d.rule];
        files_.insert(d.file);
        ++total_;
    }
    pending_.clear();
    std::cout.flush();
}

void DiagnosticReporter::printSummary() const
{
    std::cout << paint(kBold, "──────────── Summary ────────────") << "\n";

    for (const auto &rule : allRules())
    {
        if (!isRuleEnabled(rule.id))
            continue;
        auto it = perRule_.find(rule.id);
        std::size_t count = it == perRule_.end() ? 0 : it->second;

        std::string row = "  " + std::to_string(rule.id) + "  " + rule.title;
        if (row.size() < 70)
            row.append(70 - row.size(), ' ');
        row += std::to_string(count);

        std::cout << (count ? paint(kWarn, row) : paint(kDim, row)) << "\n";
    }

    std::cout << "\n";
    if (total_ == 0)
    {
        std::cout << paint(kOk, "No issues found.") << "\n";
    }
    else
    {
        std::cout << paint(kBold, "Total: " + std::to_string(total_) +
                                      (total_ == 1 ? " warning" : " warnings") + " in " +
                                      std::to_string(files_.size()) +
                                      (files_.size() == 1 ? " file" : " files"))
                  << "\n";
    }
}

void DiagnosticReporter::printJson() const
{
    llvm::json::Array arr;
    for (const auto &d : printed_)
    {
        const RuleInfo *info = findRule(d.rule);
        arr.push_back(llvm::json::Object{
            {"rule", d.rule},
            {"title", info ? info->title : ""},
            {"severity", "warning"},
            {"message", d.message},
            {"file", d.file},
            {"line", d.line},
            {"column", d.column},
            {"range", llvm::json::Object{
                          {"start", llvm::json::Object{{"line", d.startLine}, {"column", d.startColumn}}},
                          {"end", llvm::json::Object{{"line", d.endLine}, {"column", d.endColumn}}},
                      }},
        });
    }
    std::cout.flush();
    llvm::outs() << llvm::formatv("{0:2}", llvm::json::Value(std::move(arr))) << "\n";
    llvm::outs().flush();
}