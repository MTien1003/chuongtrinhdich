/* Semantics - Module kiểm tra ngữ nghĩa (Semantic Analysis) cho ngôn ngữ KPL:
 *   1. Tra cứu định danh theo quy tắc phạm vi tĩnh (static scoping) và kiểm tra khai báo.
 *   2. Kiểm tra tính hợp lệ và tương đương của kiểu dữ liệu (type checking).
 * @copyright (c) 2008, Hedspi, Hanoi University of Technology
 * @author Huu-Duc Nguyen
 * @version 1.0
 */

#include <stdlib.h>
#include <string.h>
#include "semantics.h"
#include "error.h"

/* Bảng ký hiệu và token hiện tại (dùng để lấy vị trí dòng/cột khi báo lỗi) */
extern SymTab* symtab;
extern Token* currentToken;

/******************************************************************/
/*            1. TRA CỨU VÀ KIỂM TRA KHAI BÁO ĐỊNH DANH           */
/******************************************************************/

/* Tìm kiếm đối tượng theo tên `name` theo quy tắc tầm vực tĩnh (static scoping):
 *   - Duyệt từ phạm vi hiện tại (currentScope) đi dần ra các phạm vi bao ngoài (outer).
 *   - Nếu không thấy, tìm tiếp trong danh sách đối tượng toàn cục dựng sẵn (globalObjectList
 *     chứa các hàm/thủ tục chuẩn như READI, READC, WRITEI, WRITEC, WRITELN).
 * Trả về con trỏ Object nếu tìm thấy, hoặc NULL nếu chưa khai báo.
 */
Object* lookupObject(char *name) {
  Scope* scope = symtab->currentScope;
  Object* obj;

  while (scope != NULL) {
    obj = findObject(scope->objList, name);
    if (obj != NULL) return obj;
    scope = scope->outer;
  }
  obj = findObject(symtab->globalObjectList, name);
  if (obj != NULL) return obj;
  return NULL;
}

/* Kiểm tra tên định danh `name` chưa từng được khai báo trong phạm vi hiện tại.
 * Lưu ý: chỉ kiểm tra ở currentScope (cho phép trùng tên/che khuất định danh ở phạm vi ngoài).
 * Báo lỗi ERR_DUPLICATE_IDENT nếu đã tồn tại.
 */
void checkFreshIdent(char *name) {
  if (findObject(symtab->currentScope->objList, name) != NULL)
    error(ERR_DUPLICATE_IDENT, currentToken->lineNo, currentToken->colNo);
}

/* Kiểm tra định danh `name` đã được khai báo ở phạm vi hiện tại hoặc bao ngoài */
Object* checkDeclaredIdent(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL) {
    error(ERR_UNDECLARED_IDENT,currentToken->lineNo, currentToken->colNo);
  }
  return obj;
}

/* Kiểm tra `name` đã được khai báo và đúng là một hằng số (OBJ_CONSTANT) */
Object* checkDeclaredConstant(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL)
    error(ERR_UNDECLARED_CONSTANT,currentToken->lineNo, currentToken->colNo);
  if (obj->kind != OBJ_CONSTANT)
    error(ERR_INVALID_CONSTANT,currentToken->lineNo, currentToken->colNo);

  return obj;
}

/* Kiểm tra `name` đã được khai báo và đúng là một kiểu dữ liệu (OBJ_TYPE) */
Object* checkDeclaredType(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL)
    error(ERR_UNDECLARED_TYPE,currentToken->lineNo, currentToken->colNo);
  if (obj->kind != OBJ_TYPE)
    error(ERR_INVALID_TYPE,currentToken->lineNo, currentToken->colNo);

  return obj;
}

/* Kiểm tra `name` đã được khai báo và đúng là một biến (OBJ_VARIABLE) */
Object* checkDeclaredVariable(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL)
    error(ERR_UNDECLARED_VARIABLE,currentToken->lineNo, currentToken->colNo);
  if (obj->kind != OBJ_VARIABLE)
    error(ERR_INVALID_VARIABLE,currentToken->lineNo, currentToken->colNo);

  return obj;
}

/* Kiểm tra `name` đã được khai báo và đúng là một hàm (OBJ_FUNCTION) */
Object* checkDeclaredFunction(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL)
    error(ERR_UNDECLARED_FUNCTION,currentToken->lineNo, currentToken->colNo);
  if (obj->kind != OBJ_FUNCTION)
    error(ERR_INVALID_FUNCTION,currentToken->lineNo, currentToken->colNo);

  return obj;
}

/* Kiểm tra `name` đã được khai báo và đúng là một thủ tục (OBJ_PROCEDURE) */
Object* checkDeclaredProcedure(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL)
    error(ERR_UNDECLARED_PROCEDURE,currentToken->lineNo, currentToken->colNo);
  if (obj->kind != OBJ_PROCEDURE)
    error(ERR_INVALID_PROCEDURE,currentToken->lineNo, currentToken->colNo);

  return obj;
}

/* Kiểm tra `name` có hợp lệ để xuất hiện ở vế trái phép gán (LValue) hay đối số tham biến.
 * Chỉ chấp nhận 3 trường hợp:
 *   - Biến (OBJ_VARIABLE)
 *   - Tham số (OBJ_PARAMETER)
 *   - Tên hàm hiện tại đang được định nghĩa (obj == currentScope->owner) để gán giá trị trả về
 */
Object* checkDeclaredLValueIdent(char* name) {
  Object* obj = lookupObject(name);
  if (obj == NULL)
    error(ERR_UNDECLARED_IDENT,currentToken->lineNo, currentToken->colNo);

  switch (obj->kind) {
  case OBJ_VARIABLE:
  case OBJ_PARAMETER:
    break;
  case OBJ_FUNCTION:
    // Chỉ cho phép gán cho chính hàm mà phạm vi hiện tại thuộc về
    if (obj != symtab->currentScope->owner) 
      error(ERR_INVALID_IDENT,currentToken->lineNo, currentToken->colNo);
    break;
  default:
    error(ERR_INVALID_IDENT,currentToken->lineNo, currentToken->colNo);
  }

  return obj;
}

/******************************************************************/
/*                   2. KIỂM TRA KIỂU DỮ LIỆU                     */
/******************************************************************/

/* Kiểm tra `type` phải là kiểu số nguyên (TP_INT) */
void checkIntType(Type* type) {
  if ((type != NULL) && type->typeClass == TP_INT)
    return;
  else 
    error(ERR_TYPE_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
}

/* Kiểm tra `type` phải là kiểu ký tự (TP_CHAR) */
void checkCharType(Type* type) {
  if (type->typeClass != TP_CHAR)
    error(ERR_TYPE_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
}

/* Kiểm tra `type` phải là kiểu cơ bản (TP_INT hoặc TP_CHAR) */
void checkBasicType(Type* type) {
  if ((type->typeClass != TP_INT) && (type->typeClass != TP_CHAR))
    error(ERR_TYPE_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
}

/* Kiểm tra `type` phải là kiểu mảng (TP_ARRAY) */
void checkArrayType(Type* type) {
  if (type->typeClass != TP_ARRAY)
    error(ERR_TYPE_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
}

/* Kiểm tra hai kiểu `type1` và `type2` có tương đương nhau hay không (tương đương cấu trúc):
 *   - Phải cùng loại `typeClass`.
 *   - Nếu là mảng (TP_ARRAY), phải cùng kích thước `arraySize` và kiểu phần tử `elementType`
 *     cũng phải tương đương (kiểm tra đệ quy cho mảng nhiều chiều).
 */
void checkTypeEquality(Type* type1, Type* type2) {
  if (type1->typeClass == type2->typeClass) {
    if (type1->typeClass == TP_ARRAY) {
      if (type1->arraySize != type2->arraySize)
        error(ERR_TYPE_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
      checkTypeEquality(type1->elementType, type2->elementType);
    }
  } else {
    error(ERR_TYPE_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
  }
}

