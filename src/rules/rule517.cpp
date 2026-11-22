#include "rules/rule517.hpp"
#include "diagnostics.hpp"
#include <clang/Basic/SourceManager.h>
#include <llvm/ADT/FoldingSet.h>

bool rule517::areEquivalentConds(const clang::Expr *lhs,
                                 const clang::Expr *rhs,
                                 clang::ASTContext *context)
{
    if (!lhs || !rhs || !context)
        return false;

    const clang::Expr *cleanLHS = lhs->IgnoreParenImpCasts();
    const clang::Expr *cleanRHS = rhs->IgnoreParenImpCasts();

    llvm::FoldingSetNodeID idLHS, idRHS;
    cleanLHS->Profile(idLHS, *context, true);
    cleanRHS->Profile(idRHS, *context, true);

    return idLHS == idRHS;
}

void rule517::check(clang::IfStmt *stmt, clang::ASTContext *context)
{
    if (!stmt || !context)
        return;

    const clang::Expr *firstCond = stmt->getCond();
    const clang::Stmt *elseBranch = stmt->getElse();

    while (const auto *nestedIf = llvm::dyn_cast_or_null<clang::IfStmt>(elseBranch))
    {
        if (areEquivalentConds(firstCond, nestedIf->getCond(), context))
        {
            const clang::Expr *dup = nestedIf->getCond();
            unsigned firstLine = context->getSourceManager().getSpellingLineNumber(firstCond->getBeginLoc());
            DiagnosticReporter::instance().report(
                517, dup->getBeginLoc(), dup->getSourceRange(),
                "identical condition in 'if' and 'else if' (first used at line " +
                    std::to_string(firstLine) + ")",
                *context);
        }
        elseBranch = nestedIf->getElse();
    }
}