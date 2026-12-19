#include "utils.hpp"
#include "diagnostics.hpp"

#include <clang/Basic/SourceManager.h>
#include <llvm/ADT/FoldingSet.h>

namespace utils
{
    void report(int rule, clang::SourceLocation caret, clang::SourceRange range,
                const std::string &message, clang::ASTContext &ctx)
    {
        DiagnosticReporter::instance().report(rule, caret, range, message, ctx);
    }

    static bool sameProfile(const clang::Stmt *a, const clang::Stmt *b, clang::ASTContext &ctx)
    {
        if (!a || !b)
            return false;
        llvm::FoldingSetNodeID idA, idB;
        a->Profile(idA, ctx, /*Canonical=*/false);
        b->Profile(idB, ctx, /*Canonical=*/false);
        return idA == idB;
    }

    bool sameExpr(const clang::Expr *a, const clang::Expr *b, clang::ASTContext &ctx)
    {
        if (!a || !b)
            return false;
        return sameProfile(a->IgnoreParenImpCasts(), b->IgnoreParenImpCasts(), ctx);
    }

    static const clang::Stmt *unwrapBlock(const clang::Stmt *s)
    {
        if (const auto *block = llvm::dyn_cast_or_null<clang::CompoundStmt>(s))
            if (block->size() == 1)
                return block->body_front();
        return s;
    }

    bool sameStmt(const clang::Stmt *a, const clang::Stmt *b, clang::ASTContext &ctx)
    {
        return sameProfile(unwrapBlock(a), unwrapBlock(b), ctx);
    }

    const clang::VarDecl *asVar(const clang::Expr *e)
    {
        if (!e)
            return nullptr;
        if (const auto *ref = llvm::dyn_cast<clang::DeclRefExpr>(e->IgnoreParenImpCasts()))
            return llvm::dyn_cast<clang::VarDecl>(ref->getDecl());
        return nullptr;
    }

    std::optional<llvm::APSInt> intValue(const clang::Expr *e)
    {
        if (!e)
            return std::nullopt;
        e = e->IgnoreParenImpCasts();

        bool negative = false;
        if (const auto *unary = llvm::dyn_cast<clang::UnaryOperator>(e))
        {
            if (unary->getOpcode() != clang::UO_Minus)
                return std::nullopt;
            negative = true;
            e = unary->getSubExpr()->IgnoreParenImpCasts();
        }

        const auto *lit = llvm::dyn_cast<clang::IntegerLiteral>(e);
        if (!lit)
            return std::nullopt;

        llvm::APSInt value(lit->getValue().zext(lit->getValue().getBitWidth() + 1), false);
        if (negative)
            value = -value;
        return value;
    }

    bool isZero(const clang::Expr *e)
    {
        auto v = intValue(e);
        return v && v->isZero();
    }

    unsigned lineOf(clang::SourceLocation loc, clang::ASTContext &ctx)
    {
        return ctx.getSourceManager().getSpellingLineNumber(loc);
    }

    const clang::Expr *sizeofArg(const clang::Expr *e)
    {
        if (!e)
            return nullptr;
        const auto *s = llvm::dyn_cast<clang::UnaryExprOrTypeTraitExpr>(e->IgnoreParenImpCasts());
        if (!s || s->getKind() != clang::UETT_SizeOf || s->isArgumentType())
            return nullptr;
        return s->getArgumentExpr()->IgnoreParens();
    }

    bool refersTo(const clang::Stmt *s, const clang::VarDecl *var)
    {
        if (!s)
            return false;
        if (const auto *ref = llvm::dyn_cast<clang::DeclRefExpr>(s); ref && ref->getDecl() == var)
            return true;
        for (const clang::Stmt *child : s->children())
            if (refersTo(child, var))
                return true;
        return false;
    }

    const clang::Expr *asExprStmt(const clang::Stmt *s)
    {
        const auto *e = llvm::dyn_cast_or_null<clang::Expr>(s);
        return e ? e->IgnoreImplicit() : nullptr;
    }
}