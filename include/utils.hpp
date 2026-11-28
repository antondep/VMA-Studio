
#ifndef STATICANALYZER_UTILS_HPP
#define STATICANALYZER_UTILS_HPP

#include "clang/Frontend/FrontendActions.h"
#include <llvm/ADT/FoldingSet.h>

static bool areSameExpr(clang::ASTContext *Context, const clang::Expr *First, const clang::Expr *Second);

#endif //STATICANALYZER_UTILS_HPP