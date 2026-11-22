#include "rules/rule501.hpp"
#include "diagnostics.hpp"
#include <llvm/ADT/FoldingSet.h>

bool rule501::areEquivalentSubExprs(const clang::Expr *lhs,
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

void rule501::check(clang::BinaryOperator *op, clang::ASTContext *context)
{
    if (!op || !context)
        return;

    if (op->isLogicalOp() || op->isComparisonOp() ||
        op->getOpcode() == clang::BO_Sub || op->getOpcode() == clang::BO_Div)
    {
        if (areEquivalentSubExprs(op->getLHS(), op->getRHS(), context))
        {
            DiagnosticReporter::instance().report(
                501, op->getOperatorLoc(), op->getSourceRange(),
                "identical sub-expressions to the left and right of '" +
                    op->getOpcodeStr().str() + "'",
                *context);
        }
    }
}