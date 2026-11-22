#include "rules/rule570.hpp"
#include "diagnostics.hpp"
#include <llvm/ADT/FoldingSet.h>

bool rule570::areEquivalentSubExprs(const clang::Expr *lhs,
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

void rule570::check(clang::BinaryOperator *op, clang::ASTContext *context)
{
    if (!op || !context)
        return;

    if (op->getOpcode() == clang::BO_Assign &&
        areEquivalentSubExprs(op->getLHS(), op->getRHS(), context))
    {
        DiagnosticReporter::instance().report(
            570, op->getOperatorLoc(), op->getSourceRange(),
            "variable or field is assigned to itself",
            *context);
    }
}