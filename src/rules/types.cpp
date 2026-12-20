#include "rules.hpp"
#include "utils.hpp"

#include <clang/AST/ExprCXX.h>

using namespace clang;
using namespace utils;

namespace
{
    bool isSignedInt(QualType qt)
    {
        return qt->isSignedIntegerType() && !qt->isBooleanType() && !qt->isCharType();
    }

    bool isUnsignedInt(QualType qt)
    {
        return qt->isUnsignedIntegerType() && !qt->isBooleanType() && !qt->isCharType();
    }

    // V555: signed vs unsigned comparison (e.g., int i < size_t n)
    void signedUnsignedComparison(const BinaryOperator *op, ASTContext &ctx)
    {
        if (!op->isComparisonOp())
            return;

        QualType lhs = op->getLHS()->IgnoreParenImpCasts()->getType();
        QualType rhs = op->getRHS()->IgnoreParenImpCasts()->getType();

        bool mismatch = (isSignedInt(lhs) && isUnsignedInt(rhs)) ||
                        (isUnsignedInt(lhs) && isSignedInt(rhs));
        if (!mismatch)
            return;

        if (auto v = intValue(op->getRHS()); v && !v->isNegative())
            return;
        if (auto v = intValue(op->getLHS()); v && !v->isNegative())
            return;

        report(555, op->getOperatorLoc(), op->getSourceRange(),
               "comparison between signed ('" + lhs.getAsString() + "') and unsigned ('" +
                   rhs.getAsString() + "') integer types",
               ctx);
    }

    // V550: floating-point equality comparison (a == b or a != b)
    void floatEqualityComparison(const BinaryOperator *op, ASTContext &ctx)
    {
        if (op->getOpcode() != BO_EQ && op->getOpcode() != BO_NE)
            return;

        QualType lhs = op->getLHS()->IgnoreParenImpCasts()->getType();
        QualType rhs = op->getRHS()->IgnoreParenImpCasts()->getType();

        if (!lhs->isFloatingType() && !rhs->isFloatingType())
            return;

        report(550, op->getOperatorLoc(), op->getSourceRange(),
               "direct equality comparison on floating-point values; consider using an epsilon tolerance",
               ctx);
    }

    // V901 (custom): narrowing implicit conversion (floating -> int, or wider int -> narrower int)
    void narrowingImplicitCast(const ImplicitCastExpr *cast, ASTContext &ctx)
    {
        CastKind kind = cast->getCastKind();
        const Expr *sub = cast->getSubExpr();
        if (!sub)
            return;

        QualType from = sub->getType();
        QualType to = cast->getType();
        if (to->isBooleanType() || from->isBooleanType())
            return;

        if (kind == CK_FloatingToIntegral)
        {
            report(901, cast->getBeginLoc(), cast->getSourceRange(),
                   "implicit narrowing conversion from '" + from.getAsString() + "' to '" +
                       to.getAsString() + "' may lose precision",
                   ctx);
        }
        else if (kind == CK_IntegralCast && from->isIntegerType() && to->isIntegerType())
        {
            if (intValue(sub))
                return;
            uint64_t fromBits = ctx.getTypeSize(from);
            uint64_t toBits = ctx.getTypeSize(to);
            if (fromBits > toBits && !to->isCharType())
            {
                report(901, cast->getBeginLoc(), cast->getSourceRange(),
                       "implicit narrowing conversion from '" + from.getAsString() + "' to '" +
                           to.getAsString() + "' may truncate value",
                       ctx);
            }
        }
    }

    // V902 (custom): C-style cast in C++ code, e.g. (int)x
    void cStyleCast(const CStyleCastExpr *cast, ASTContext &ctx)
    {
        if (cast->getTypeAsWritten()->isVoidType())
            return;

        report(902, cast->getLParenLoc(), cast->getSourceRange(),
               "C-style cast to '" + cast->getTypeAsWritten().getAsString() +
                   "'; prefer 'static_cast', 'reinterpret_cast', or 'const_cast'",
               ctx);
    }
}

namespace rules
{
    void onTypeBinaryOp(const BinaryOperator *op, ASTContext &ctx)
    {
        signedUnsignedComparison(op, ctx);
        floatEqualityComparison(op, ctx);
    }

    void onTypeImplicitCast(const ImplicitCastExpr *cast, ASTContext &ctx)
    {
        narrowingImplicitCast(cast, ctx);
    }

    void onCStyleCast(const CStyleCastExpr *cast, ASTContext &ctx)
    {
        cStyleCast(cast, ctx);
    }
}