#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>
#include <clang/AST/ParentMapContext.h>
#include <llvm/ADT/StringExtras.h>

using namespace clang;
using namespace utils;

namespace
{
    // V501: b - b, x == x, a && a
    void identicalOperands(const BinaryOperator *op, ASTContext &ctx)
    {
        bool applies = op->isLogicalOp() || op->isComparisonOp() ||
                       op->getOpcode() == BO_Sub || op->getOpcode() == BO_Div;
        if (applies && sameExpr(op->getLHS(), op->getRHS(), ctx))
            report(501, op->getOperatorLoc(), op->getSourceRange(),
                   "identical sub-expressions to the left and right of '" + op->getOpcodeStr().str() + "'",
                   ctx);
    }

    // V634: a & 1 == 0  is parsed as  a & (1 == 0)
    void bitwiseVsComparison(const BinaryOperator *op, ASTContext &ctx)
    {
        if (!op->isBitwiseOp())
            return;
        auto isBareComparison = [](const Expr *e)
        {
            const auto *bin = dyn_cast<BinaryOperator>(e->IgnoreImpCasts());
            return bin && bin->isComparisonOp();
        };
        if (isBareComparison(op->getLHS()) || isBareComparison(op->getRHS()))
            report(634, op->getOperatorLoc(), op->getSourceRange(),
                   "suspicious precedence between bitwise '" + op->getOpcodeStr().str() +
                       "' and comparison operator",
                   ctx);
    }

    // V514: sizeof(p) / sizeof(p[0]) where p is a pointer, not an array.
    void sizeofPointerDivision(const BinaryOperator *op, ASTContext &ctx)
    {
        if (op->getOpcode() != BO_Div)
            return;
        const Expr *lhsArg = sizeofArg(op->getLHS());
        if (!lhsArg || !sizeofArg(op->getRHS()))
            return;
        const VarDecl *var = asVar(lhsArg);
        if (var && var->getType()->isPointerType())
            report(514, op->getOperatorLoc(), op->getSourceRange(),
                   "'" + var->getNameAsString() +
                       "' is a pointer, so sizeof gives the pointer size, not the number of elements",
                   ctx);
    }

    // V610: x << 32 on a 32-bit int, x >> -1
    void badShift(const BinaryOperator *op, ASTContext &ctx)
    {
        BinaryOperatorKind k = op->getOpcode();
        if (k != BO_Shl && k != BO_Shr && k != BO_ShlAssign && k != BO_ShrAssign)
            return;
        auto amount = intValue(op->getRHS());
        if (!amount)
            return;

        QualType shifted = op->getType();
        if (const auto *compound = dyn_cast<CompoundAssignOperator>(op))
            shifted = compound->getComputationLHSType();
        if (!shifted->isIntegerType())
            return;
        llvm::APSInt width(llvm::APInt(64, ctx.getTypeSize(shifted)), false);

        if (amount->isNegative())
            report(610, op->getOperatorLoc(), op->getSourceRange(),
                   "shift by a negative amount is undefined behavior", ctx);
        else if (llvm::APSInt::compareValues(*amount, width) >= 0)
            report(610, op->getOperatorLoc(), op->getSourceRange(),
                   "shift by " + llvm::toString(*amount, 10) + " is undefined behavior for a " +
                       std::to_string(ctx.getTypeSize(shifted)) + "-bit value",
                   ctx);
    }

    // V570: a = a
    void selfAssignment(const BinaryOperator *op, ASTContext &ctx)
    {
        if (op->getOpcode() == BO_Assign && sameExpr(op->getLHS(), op->getRHS(), ctx))
            report(570, op->getOperatorLoc(), op->getSourceRange(),
                   "variable or field is assigned to itself", ctx);
    }

    // V547: x == 1 && x == 2  (always false),  x != 1 || x != 2  (always true)
    void alwaysTrueOrFalse(const BinaryOperator *op, ASTContext &ctx)
    {
        BinaryOperatorKind cmp;
        if (op->getOpcode() == BO_LAnd)
            cmp = BO_EQ;
        else if (op->getOpcode() == BO_LOr)
            cmp = BO_NE;
        else
            return;

        auto split = [cmp](const Expr *e, const Expr *&var, llvm::APSInt &val)
        {
            const auto *bin = dyn_cast<BinaryOperator>(e->IgnoreParenImpCasts());
            if (!bin || bin->getOpcode() != cmp)
                return false;
            if (auto v = intValue(bin->getRHS()))
            {
                var = bin->getLHS();
                val = *v;
                return true;
            }
            if (auto v = intValue(bin->getLHS()))
            {
                var = bin->getRHS();
                val = *v;
                return true;
            }
            return false;
        };

        const Expr *leftVar = nullptr, *rightVar = nullptr;
        llvm::APSInt leftVal, rightVal;
        if (split(op->getLHS(), leftVar, leftVal) && split(op->getRHS(), rightVar, rightVal) &&
            sameExpr(leftVar, rightVar, ctx) && llvm::APSInt::compareValues(leftVal, rightVal) != 0)
            report(547, op->getOperatorLoc(), op->getSourceRange(),
                   std::string("expression is always ") + (cmp == BO_EQ ? "false" : "true"), ctx);
    }

    // V609: x / 0, x % 0, x /= 0
    void divisionByZero(const BinaryOperator *op, ASTContext &ctx)
    {
        BinaryOperatorKind k = op->getOpcode();
        if (k != BO_Div && k != BO_Rem && k != BO_DivAssign && k != BO_RemAssign)
            return;
        if (op->getType()->isIntegerType() && isZero(op->getRHS()))
            report(609, op->getOperatorLoc(), op->getSourceRange(), "division by zero", ctx);
    }

    // V636: double d = a / b;  -- a / b is integer division, the fraction is lost
    void integerDivisionToFloat(const ImplicitCastExpr *cast, ASTContext &ctx)
    {
        if (cast->getCastKind() != CK_IntegralToFloating)
            return;
        const auto *div = dyn_cast<BinaryOperator>(cast->getSubExpr()->IgnoreParens());
        if (div && div->getOpcode() == BO_Div && div->getType()->isIntegerType())
            report(636, div->getOperatorLoc(), div->getSourceRange(),
                   "integer division result is converted to floating point; the fractional part is lost",
                   ctx);
    }
}

namespace rules
{
    // V557: int a[10]; a[10] = 0;   (&a[10], the end pointer, is allowed)
    void onArraySubscript(const ArraySubscriptExpr *e, ASTContext &ctx)
    {
        const ConstantArrayType *array = ctx.getAsConstantArrayType(e->getBase()->IgnoreParenImpCasts()->getType());
        auto index = intValue(e->getIdx());
        if (!array || !index)
            return;

        for (const DynTypedNode &parent : ctx.getParents(*e))
            if (const auto *u = parent.get<UnaryOperator>(); u && u->getOpcode() == UO_AddrOf)
                return;

        uint64_t size = array->getSize().getZExtValue();
        if (index->isNegative() || index->getZExtValue() >= size)
            report(557, e->getIdx()->getExprLoc(), e->getSourceRange(),
                   "array index " + llvm::toString(*index, 10) + " is out of bounds (array has " +
                       std::to_string(size) + " elements)",
                   ctx);
    }

    void onBinaryOperator(const BinaryOperator *op, ASTContext &ctx)
    {
        identicalOperands(op, ctx);
        bitwiseVsComparison(op, ctx);
        sizeofPointerDivision(op, ctx);
        selfAssignment(op, ctx);
        alwaysTrueOrFalse(op, ctx);
        divisionByZero(op, ctx);
        badShift(op, ctx);
    }

    void onImplicitCast(const ImplicitCastExpr *cast, ASTContext &ctx)
    {
        integerDivisionToFloat(cast, ctx);
    }
}