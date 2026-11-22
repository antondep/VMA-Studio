#include "rules/rule502.hpp"
#include "diagnostics.hpp"

bool rule502::isUnparenthesizedComparison(const clang::Expr *expr)
{
    if (!expr)
        return false;

    const clang::Expr *cleanExpr = expr->IgnoreImpCasts();

    if (const auto *binOp = llvm::dyn_cast<clang::BinaryOperator>(cleanExpr))
        return binOp->isComparisonOp();

    return false;
}

void rule502::check(clang::BinaryOperator *op, clang::ASTContext *context)
{
    if (!op || !context)
        return;

    if (op->isBitwiseOp())
    {
        if (isUnparenthesizedComparison(op->getLHS()) ||
            isUnparenthesizedComparison(op->getRHS()))
        {
            DiagnosticReporter::instance().report(
                502, op->getOperatorLoc(), op->getSourceRange(),
                "suspicious precedence between bitwise '" + op->getOpcodeStr().str() +
                    "' and comparison operator",
                *context);
        }
    }
}