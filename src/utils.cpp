#include "../include/utils.hpp"

static bool areSameExpr(clang::ASTContext *Context, const clang::Expr *First, const clang::Expr *Second) {
    if (!First || !Second) {
        return false;
    }

    llvm::FoldingSetNodeID FirstID, SecondID;
    First->Profile(FirstID, *Context, true);
    Second->Profile(SecondID, *Context, true);

    return FirstID == SecondID;
}
