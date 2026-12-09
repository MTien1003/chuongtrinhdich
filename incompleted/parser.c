/* Parser - Bộ phân tích cú pháp đệ quy xuống (Recursive Descent Parser)
 * kết hợp kiểm tra ngữ nghĩa và xây dựng bảng ký hiệu cho ngôn ngữ KPL.
 * @copyright (c) 2008, Hedspi, Hanoi University of Technology
 * @author Huu-Duc Nguyen
 * @version 1.0
 */
#include <stdio.h>
#include <stdlib.h>

#include "reader.h"
#include "scanner.h"
#include "parser.h"
#include "semantics.h"
#include "error.h"
#include "debug.h"

/* Hai con trỏ token phục vụ phân tích LL(1):
 *   - currentToken: token vừa được tiêu thụ bởi hàm eat()
 *   - lookAhead:    token kế tiếp sắp được xét để quyết định nhánh văn phạm
 */
Token *currentToken;
Token *lookAhead;

/* Các kiểu cơ bản và bảng ký hiệu toàn cục (định nghĩa ở module symtab) */
extern Type* intType;
extern Type* charType;
extern SymTab* symtab;

/* Dịch cửa sổ đọc sang token tiếp theo:
 * currentToken cũ được giải phóng, lookAhead trở thành currentToken,
 * và lookAhead nhận token hợp lệ kế tiếp từ Scanner.
 */
void scan(void) {
  Token* tmp = currentToken;
  currentToken = lookAhead;
  lookAhead = getValidToken();
  free(tmp);
}

/* Kiểm tra và tiêu thụ token mong đợi (tokenType).
 * Nếu lookAhead khớp -> gọi scan() để đi tiếp; ngược lại báo lỗi thiếu token.
 */
void eat(TokenType tokenType) {
  if (lookAhead->tokenType == tokenType) {
    scan();
  } else missingToken(tokenType, lookAhead->lineNo, lookAhead->colNo);
}

/* Phân tích toàn bộ chương trình:
 *   Program ::= PROGRAM <Ident> ; <Block> .
 */
void compileProgram(void) {
  Object* program;

  eat(KW_PROGRAM);
  eat(TK_IDENT);

  // Tạo đối tượng chương trình và mở phạm vi (scope) toàn cục
  program = createProgramObject(currentToken->string);
  enterBlock(program->progAttrs->scope);

  eat(SB_SEMICOLON);

  compileBlock();
  eat(SB_PERIOD);

  // Đóng phạm vi chương trình sau khi phân tích xong
  exitBlock();
}

/* Phân tích phần khai báo hằng (nếu có), sau đó chuyển sang compileBlock2():
 *   Block ::= CONST <Ident> = <Constant> ; { <Ident> = <Constant> ; } <Block2>
 *           | <Block2>
 */
void compileBlock(void) {
  Object* constObj;
  ConstantValue* constValue;

  if (lookAhead->tokenType == KW_CONST) {
    eat(KW_CONST);

    do {
      eat(TK_IDENT);
      
      // Kiểm tra tên hằng chưa bị trùng trong phạm vi hiện tại
      checkFreshIdent(currentToken->string);
      constObj = createConstantObject(currentToken->string);
      
      eat(SB_EQ);
      constValue = compileConstant();
      
      // Gán giá trị hằng và đăng ký vào bảng ký hiệu
      constObj->constAttrs->value = constValue;
      declareObject(constObj);
      
      eat(SB_SEMICOLON);
    } while (lookAhead->tokenType == TK_IDENT);

    compileBlock2();
  } 
  else compileBlock2();
}

/* Phân tích phần khai báo kiểu (nếu có), sau đó chuyển sang compileBlock3():
 *   Block2 ::= TYPE <Ident> = <Type> ; { <Ident> = <Type> ; } <Block3>
 *            | <Block3>
 */
void compileBlock2(void) {
  Object* typeObj;
  Type* actualType;

  if (lookAhead->tokenType == KW_TYPE) {
    eat(KW_TYPE);

    do {
      eat(TK_IDENT);
      
      // Kiểm tra tên kiểu chưa tồn tại trong phạm vi hiện tại
      checkFreshIdent(currentToken->string);
      typeObj = createTypeObject(currentToken->string);
      
      eat(SB_EQ);
      actualType = compileType();
      
      // Lưu kiểu thực tế và đăng ký vào bảng ký hiệu
      typeObj->typeAttrs->actualType = actualType;
      declareObject(typeObj);
      
      eat(SB_SEMICOLON);
    } while (lookAhead->tokenType == TK_IDENT);

    compileBlock3();
  } 
  else compileBlock3();
}

/* Phân tích phần khai báo biến (nếu có), sau đó chuyển sang compileBlock4():
 *   Block3 ::= VAR <Ident> : <Type> ; { <Ident> : <Type> ; } <Block4>
 *            | <Block4>
 */
void compileBlock3(void) {
  Object* varObj;
  Type* varType;

  if (lookAhead->tokenType == KW_VAR) {
    eat(KW_VAR);

    do {
      eat(TK_IDENT);
      
      // Kiểm tra tên biến chưa tồn tại trong phạm vi hiện tại
      checkFreshIdent(currentToken->string);
      varObj = createVariableObject(currentToken->string);

      eat(SB_COLON);
      varType = compileType();
      
      // Gán kiểu dữ liệu cho biến và đăng ký vào bảng ký hiệu
      varObj->varAttrs->type = varType;
      declareObject(varObj);
      
      eat(SB_SEMICOLON);
    } while (lookAhead->tokenType == TK_IDENT);

    compileBlock4();
  } 
  else compileBlock4();
}

/* Phân tích phần khai báo hàm/thủ tục con rồi đến thân khối lệnh */
void compileBlock4(void) {
  compileSubDecls();
  compileBlock5();
}

/* Phân tích thân khối lệnh:
 *   Block5 ::= BEGIN <Statements> END
 */
void compileBlock5(void) {
  eat(KW_BEGIN);
  compileStatements();
  eat(KW_END);
}

/* Phân tích danh sách các khai báo chương trình con (FUNCTION / PROCEDURE) */
void compileSubDecls(void) {
  while ((lookAhead->tokenType == KW_FUNCTION) || (lookAhead->tokenType == KW_PROCEDURE)) {
    if (lookAhead->tokenType == KW_FUNCTION)
      compileFuncDecl();
    else compileProcDecl();
  }
}

/* Phân tích khai báo hàm:
 *   FuncDecl ::= FUNCTION <Ident> <Params> : <BasicType> ; <Block> ;
 */
void compileFuncDecl(void) {
  Object* funcObj;
  Type* returnType;

  eat(KW_FUNCTION);
  eat(TK_IDENT);

  // Đăng ký hàm vào phạm vi cha trước khi mở phạm vi riêng của hàm (hỗ trợ đệ quy)
  checkFreshIdent(currentToken->string);
  funcObj = createFunctionObject(currentToken->string);
  declareObject(funcObj);

  enterBlock(funcObj->funcAttrs->scope);
  
  compileParams();

  eat(SB_COLON);
  returnType = compileBasicType();      // Kiểu trả về của hàm chỉ có thể là kiểu cơ bản (INT/CHAR)
  funcObj->funcAttrs->returnType = returnType;

  eat(SB_SEMICOLON);
  compileBlock();
  eat(SB_SEMICOLON);

  exitBlock();
}

/* Phân tích khai báo thủ tục:
 *   ProcDecl ::= PROCEDURE <Ident> <Params> ; <Block> ;
 */
void compileProcDecl(void) {
  Object* procObj;

  eat(KW_PROCEDURE);
  eat(TK_IDENT);

  // Đăng ký thủ tục vào phạm vi cha rồi mở phạm vi riêng của thủ tục
  checkFreshIdent(currentToken->string);
  procObj = createProcedureObject(currentToken->string);
  declareObject(procObj);

  enterBlock(procObj->procAttrs->scope);

  compileParams();

  eat(SB_SEMICOLON);
  compileBlock();
  eat(SB_SEMICOLON);

  exitBlock();
}

/* Phân tích hằng không dấu (số nguyên, tên hằng đã khai báo, hoặc hằng ký tự) */
ConstantValue* compileUnsignedConstant(void) {
  ConstantValue* constValue;
  Object* obj;

  switch (lookAhead->tokenType) {
  case TK_NUMBER:
    eat(TK_NUMBER);
    constValue = makeIntConstant(currentToken->value);
    break;
  case TK_IDENT:
    eat(TK_IDENT);

    obj = checkDeclaredConstant(currentToken->string);
    constValue = duplicateConstantValue(obj->constAttrs->value);

    break;
  case TK_CHAR:
    eat(TK_CHAR);
    constValue = makeCharConstant(currentToken->string[0]);
    break;
  default:
    error(ERR_INVALID_CONSTANT, lookAhead->lineNo, lookAhead->colNo);
    break;
  }
  return constValue;
}

/* Phân tích biểu thức hằng (có thể có dấu '+'/'-' trước hằng nguyên, hoặc hằng ký tự):
 *   Constant ::= + <Constant2> | - <Constant2> | <Constant2> | <Char>
 */
ConstantValue* compileConstant(void) {
  ConstantValue* constValue;

  switch (lookAhead->tokenType) {
  case SB_PLUS:
    eat(SB_PLUS);
    constValue = compileConstant2();
    break;
  case SB_MINUS:
    eat(SB_MINUS);
    constValue = compileConstant2();
    constValue->intValue = - constValue->intValue; // Đổi dấu giá trị hằng nguyên
    break;
  case TK_CHAR:
    eat(TK_CHAR);
    constValue = makeCharConstant(currentToken->string[0]);
    break;
  default:
    constValue = compileConstant2();
    break;
  }
  return constValue;
}

/* Phân tích hằng số nguyên (số nguyên trực tiếp hoặc tên hằng nguyên đã khai báo) */
ConstantValue* compileConstant2(void) {
  ConstantValue* constValue;
  Object* obj;

  switch (lookAhead->tokenType) {
  case TK_NUMBER:
    eat(TK_NUMBER);
    constValue = makeIntConstant(currentToken->value);
    break;
  case TK_IDENT:
    eat(TK_IDENT);
    obj = checkDeclaredConstant(currentToken->string);
    // Phải là hằng kiểu nguyên (TP_INT)
    if (obj->constAttrs->value->type == TP_INT)
      constValue = duplicateConstantValue(obj->constAttrs->value);
    else
      error(ERR_UNDECLARED_INT_CONSTANT,currentToken->lineNo, currentToken->colNo);
    break;
  default:
    error(ERR_INVALID_CONSTANT, lookAhead->lineNo, lookAhead->colNo);
    break;
  }
  return constValue;
}

/* Phân tích kiểu dữ liệu:
 *   Type ::= INTEGER | CHAR | ARRAY (. <Number> .) OF <Type> | <TypeIdent>
 */
Type* compileType(void) {
  Type* type;
  Type* elementType;
  int arraySize;
  Object* obj;

  switch (lookAhead->tokenType) {
  case KW_INTEGER: 
    eat(KW_INTEGER);
    type =  makeIntType();
    break;
  case KW_CHAR: 
    eat(KW_CHAR); 
    type = makeCharType();
    break;
  case KW_ARRAY:
    eat(KW_ARRAY);
    eat(SB_LSEL);                       // '(.'
    eat(TK_NUMBER);

    arraySize = currentToken->value;

    eat(SB_RSEL);                       // '.)'
    eat(KW_OF);
    elementType = compileType();        // Đệ quy cho phép mảng nhiều chiều
    type = makeArrayType(arraySize, elementType);
    break;
  case TK_IDENT:                        // Kiểu do người dùng định nghĩa trước đó
    eat(TK_IDENT);
    obj = checkDeclaredType(currentToken->string);
    type = duplicateType(obj->typeAttrs->actualType);
    break;
  default:
    error(ERR_INVALID_TYPE, lookAhead->lineNo, lookAhead->colNo);
    break;
  }
  return type;
}

/* Phân tích kiểu cơ bản (chỉ chấp nhận INTEGER hoặc CHAR) */
Type* compileBasicType(void) {
  Type* type;

  switch (lookAhead->tokenType) {
  case KW_INTEGER: 
    eat(KW_INTEGER); 
    type = makeIntType();
    break;
  case KW_CHAR: 
    eat(KW_CHAR); 
    type = makeCharType();
    break;
  default:
    error(ERR_INVALID_BASICTYPE, lookAhead->lineNo, lookAhead->colNo);
    break;
  }
  return type;
}

/* Phân tích danh sách tham số hình thức (tùy chọn):
 *   Params ::= ( <Param> { ; <Param> } ) | epsilon
 */
void compileParams(void) {
  if (lookAhead->tokenType == SB_LPAR) {
    eat(SB_LPAR);
    compileParam();
    while (lookAhead->tokenType == SB_SEMICOLON) {
      eat(SB_SEMICOLON);
      compileParam();
    }
    eat(SB_RPAR);
  }
}

/* Phân tích một tham số hình thức:
 *   Param ::= [ VAR ] <Ident> : <BasicType>
 * Không có VAR -> truyền tham trị (PARAM_VALUE); có VAR -> truyền tham biến (PARAM_REFERENCE).
 */
void compileParam(void) {
  Object* param;
  Type* type;
  enum ParamKind paramKind;

  switch (lookAhead->tokenType) {
  case TK_IDENT:
    paramKind = PARAM_VALUE;
    break;
  case KW_VAR:
    eat(KW_VAR);
    paramKind = PARAM_REFERENCE;
    break;
  default:
    error(ERR_INVALID_PARAMETER, lookAhead->lineNo, lookAhead->colNo);
    break;
  }

  eat(TK_IDENT);
  checkFreshIdent(currentToken->string);
  param = createParameterObject(currentToken->string, paramKind, symtab->currentScope->owner);
  eat(SB_COLON);
  type = compileBasicType();            // Tham số chỉ nhận kiểu cơ bản
  param->paramAttrs->type = type;
  declareObject(param);
}

/* Phân tích danh sách câu lệnh ngăn cách bởi dấu ';' */
void compileStatements(void) {
  compileStatement();
  while (lookAhead->tokenType == SB_SEMICOLON) {
    eat(SB_SEMICOLON);
    compileStatement();
  }
}

/* Phân tích một câu lệnh đơn dựa vào token lookAhead */
void compileStatement(void) {
  switch (lookAhead->tokenType) {
  case TK_IDENT:            // Câu lệnh gán
    compileAssignSt();
    break;
  case KW_CALL:             // Câu lệnh gọi thủ tục
    compileCallSt();
    break;
  case KW_BEGIN:            // Khối lệnh ghép BEGIN ... END
    compileGroupSt();
    break;
  case KW_IF:               // Câu lệnh điều kiện IF ... THEN ... [ELSE ...]
    compileIfSt();
    break;
  case KW_WHILE:            // Vòng lặp WHILE ... DO ...
    compileWhileSt();
    break;
  case KW_FOR:              // Vòng lặp FOR ... := ... TO ... DO ...
    compileForSt();
    break;
  /* Câu lệnh rỗng (EmptySt): hợp lệ nếu lookAhead thuộc tập FOLLOW(Statement) */
  case SB_SEMICOLON:
  case KW_END:
  case KW_ELSE:
    break;
  default:
    error(ERR_INVALID_STATEMENT, lookAhead->lineNo, lookAhead->colNo);
    break;
  }
}

/* Phân tích vế trái (LValue) dùng trong phép gán hoặc đối số truyền tham biến.
 * LValue có thể là: biến (kèm chỉ số mảng nếu là mảng), tham số, hoặc tên hàm hiện tại
 * (trong KPL, gán giá trị trả về của hàm bằng cách gán cho chính tên hàm).
 * Trả về kiểu dữ liệu của LValue.
 */
Type* compileLValue(void) {
  Object* var;
  Type* varType;

  eat(TK_IDENT);
  // Kiểm tra định danh đã khai báo và hợp lệ để làm LValue (biến, tham số hoặc tên hàm hiện tại)
  var = checkDeclaredLValueIdent(currentToken->string);
  
  switch (var->kind) {
  case OBJ_VARIABLE:
    // Nếu là biến mảng kèm chỉ số (. i .), trả về kiểu phần tử tương ứng
    varType = compileIndexes(var->varAttrs->type);
    break;
  case OBJ_PARAMETER:
    varType = var->paramAttrs->type;
    break;
  case OBJ_FUNCTION:
    varType = var->funcAttrs->returnType;
    break;
  default:
    error(ERR_INVALID_LVALUE, currentToken->lineNo, currentToken->colNo);
    break;
  }

  return varType;
}

/* Phân tích câu lệnh gán và kiểm tra tương thích kiểu giữa 2 vế:
 *   AssignSt ::= <LValue> := <Expression>
 */
void compileAssignSt(void) {
  Type* lvalueType;
  Type* expType;
  
  lvalueType = compileLValue();
  eat(SB_ASSIGN);
  expType = compileExpression();
  checkTypeEquality(lvalueType, expType); // Vế trái và vế phải phải cùng kiểu
}

/* Phân tích câu lệnh gọi thủ tục:
 *   CallSt ::= CALL <ProcIdent> <Arguments>
 */
void compileCallSt(void) {
  Object* proc;

  eat(KW_CALL);
  eat(TK_IDENT);

  proc = checkDeclaredProcedure(currentToken->string);

  compileArguments(proc->procAttrs->paramList);
}

/* Phân tích khối lệnh ghép: BEGIN <Statements> END */
void compileGroupSt(void) {
  eat(KW_BEGIN);
  compileStatements();
  eat(KW_END);
}

/* Phân tích câu lệnh rẽ nhánh IF <Condition> THEN <Statement> [ELSE <Statement>] */
void compileIfSt(void) {
  eat(KW_IF);
  compileCondition();
  eat(KW_THEN);
  compileStatement();
  if (lookAhead->tokenType == KW_ELSE) 
    compileElseSt();
}

/* Phân tích nhánh ELSE của câu lệnh IF */
void compileElseSt(void) {
  eat(KW_ELSE);
  compileStatement();
}

/* Phân tích vòng lặp WHILE <Condition> DO <Statement> */
void compileWhileSt(void) {
  eat(KW_WHILE);
  compileCondition();
  eat(KW_DO);
  compileStatement();
}

/* Phân tích vòng lặp FOR:
 *   ForSt ::= FOR <VarIdent> := <Expr1> TO <Expr2> DO <Statement>
 * Kiểm tra biến chạy, giá trị đầu và giá trị cuối đều phải có kiểu INTEGER.
 */
void compileForSt(void) {
  Object* var;
  Type* type1;
  Type* type2;
  
  eat(KW_FOR);
  eat(TK_IDENT);

  // Biến chạy phải là biến đã khai báo và có kiểu nguyên
  var = checkDeclaredVariable(currentToken->string);
  checkIntType(var->varAttrs->type);

  eat(SB_ASSIGN);
  type1 = compileExpression();
  checkIntType(type1);                  // Biểu thức khởi đầu phải có kiểu nguyên

  eat(KW_TO);
  type2 = compileExpression();
  checkIntType(type2);                  // Biểu thức kết thúc phải có kiểu nguyên

  eat(KW_DO);
  compileStatement();
}

/* Phân tích một đối số thực và kiểm tra khớp với tham số hình thức `param`:
 *   - Nếu tham số truyền tham trị (PARAM_VALUE): đối số là biểu thức bất kỳ cùng kiểu.
 *   - Nếu tham số truyền tham biến (PARAM_REFERENCE): đối số bắt buộc phải là LValue cùng kiểu.
 */
void compileArgument(Object* param) {
  Type* argType;
  
  if (param->paramAttrs->kind == PARAM_VALUE) {
    argType = compileExpression();
    checkTypeEquality(argType, param->paramAttrs->type);
  } else {
    argType = compileLValue();
    checkTypeEquality(argType, param->paramAttrs->type);
  }
}

/* Phân tích danh sách đối số thực khi gọi hàm/thủ tục và so khớp với `paramList`:
 *   Arguments ::= ( <Argument> { , <Argument> } ) | epsilon
 * Kiểm tra số lượng đối số phải khớp chính xác với số lượng tham số khai báo.
 */
void compileArguments(ObjectNode* paramList) {
  ObjectNode* node = paramList;
  
  switch (lookAhead->tokenType) {
  case SB_LPAR:
    eat(SB_LPAR);
    // Truyền đối số nhưng hàm/thủ tục không có tham số nào -> lỗi
    if (node == NULL)
      error(ERR_PARAMETERS_ARGUMENTS_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
    compileArgument(node->object);
    node = node->next;

    while (lookAhead->tokenType == SB_COMMA) {
      eat(SB_COMMA);
      // Số đối số truyền vào nhiều hơn số tham số -> lỗi
      if (node == NULL)
        error(ERR_PARAMETERS_ARGUMENTS_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
      compileArgument(node->object);
      node = node->next;
    }
    
    // Số đối số truyền vào ít hơn số tham số -> lỗi
    if (node != NULL)
      error(ERR_PARAMETERS_ARGUMENTS_INCONSISTENCY, currentToken->lineNo, currentToken->colNo);
    
    eat(SB_RPAR);
    break;
  /* Không có cặp ngoặc '()' (lời gọi không đối số): kiểm tra tập FOLLOW(Arguments) */
  case SB_TIMES:
  case SB_SLASH:
  case SB_PLUS:
  case SB_MINUS:
  case KW_TO:
  case KW_DO:
  case SB_RPAR:
  case SB_COMMA:
  case SB_EQ:
  case SB_NEQ:
  case SB_LE:
  case SB_LT:
  case SB_GE:
  case SB_GT:
  case SB_RSEL:
  case SB_SEMICOLON:
  case KW_END:
  case KW_ELSE:
  case KW_THEN:
    break;
  default:
    error(ERR_INVALID_ARGUMENTS, lookAhead->lineNo, lookAhead->colNo);
  }
}

/* Phân tích biểu thức điều kiện:
 *   Condition ::= <Expression> (= | != | <= | < | >= | >) <Expression>
 * Cả hai vế phải là kiểu cơ bản (INT hoặc CHAR) và cùng kiểu với nhau.
 */
void compileCondition(void) {
  Type* type1;
  Type* type2;
  
  type1 = compileExpression();
  checkBasicType(type1);

  switch (lookAhead->tokenType) {
  case SB_EQ:
    eat(SB_EQ);
    break;
  case SB_NEQ:
    eat(SB_NEQ);
    break;
  case SB_LE:
    eat(SB_LE);
    break;
  case SB_LT:
    eat(SB_LT);
    break;
  case SB_GE:
    eat(SB_GE);
    break;
  case SB_GT:
    eat(SB_GT);
    break;
  default:
    error(ERR_INVALID_COMPARATOR, lookAhead->lineNo, lookAhead->colNo);
  }

  type2 = compileExpression();
  checkBasicType(type2);
  checkTypeEquality(type1, type2);
}

/* Phân tích biểu thức (xử lý toán tử dấu '+' / '-' một ngôi ở đầu nếu có):
 *   Expression ::= [ + | - ] <Expression2>
 */
Type* compileExpression(void) {
  Type* type;
  
  switch (lookAhead->tokenType) {
  case SB_PLUS:
    eat(SB_PLUS);
    type = compileExpression2();
    checkIntType(type);                 // Toán tử '+' một ngôi chỉ áp dụng cho kiểu nguyên
    break;
  case SB_MINUS:
    eat(SB_MINUS);
    type = compileExpression2();
    checkIntType(type);                 // Toán tử '-' một ngôi chỉ áp dụng cho kiểu nguyên
    break;
  default:
    type = compileExpression2();
  }
  return type;
}

/* Phân tích phần thân biểu thức (đã khử đệ quy trái):
 *   Expression2 ::= <Term> <Expression3>
 */
Type* compileExpression2(void) {
  Type* type1;
  Type* type2;

  type1 = compileTerm();
  type2 = compileExpression3();
  if (type2 == NULL) return type1;      // Không có phép cộng/trừ tiếp theo
  else {
    checkTypeEquality(type1,type2);     // Các toán hạng của '+'/'-' phải cùng kiểu (INT)
    return type1;
  }
}

/* Phân tích phần đuôi cộng/trừ của biểu thức:
 *   Expression3 ::= (+ | -) <Term> <Expression3> | epsilon
 * Trả về kiểu của vế phải (TP_INT) nếu có phép cộng/trừ, ngược lại trả về NULL.
 */
Type* compileExpression3(void) {
  Type* type1;
  Type* type2;

  switch (lookAhead->tokenType) {
  case SB_PLUS:
    eat(SB_PLUS);
    type1 = compileTerm();
    checkIntType(type1);
    type2 = compileExpression3();
    if (type2 != NULL)
      checkIntType(type2);
    return type1;
    break;
  case SB_MINUS:
    eat(SB_MINUS);
    type1 = compileTerm();
    checkIntType(type1);
    type2 = compileExpression3();
    if (type2 != NULL)
      checkIntType(type2);
    return type1;
    break;
  /* Nhánh epsilon: kiểm tra lookAhead thuộc tập FOLLOW(Expression3) */
  case KW_TO:
  case KW_DO:
  case SB_RPAR:
  case SB_COMMA:
  case SB_EQ:
  case SB_NEQ:
  case SB_LE:
  case SB_LT:
  case SB_GE:
  case SB_GT:
  case SB_RSEL:
  case SB_SEMICOLON:
  case KW_END:
  case KW_ELSE:
  case KW_THEN:
    return NULL;
    break;
  default:
    error(ERR_INVALID_EXPRESSION, lookAhead->lineNo, lookAhead->colNo);
    return NULL;
  }
}

/* Phân tích số hạng (Term - mức ưu tiên phép nhân/chia):
 *   Term ::= <Factor> <Term2>
 */
Type* compileTerm(void) {
  Type* type;

  type = compileFactor();
  compileTerm2();

  return type;
}

/* Phân tích phần đuôi nhân/chia của số hạng:
 *   Term2 ::= (* | /) <Factor> <Term2> | epsilon
 */
void compileTerm2(void) {
  Type* type;

  switch (lookAhead->tokenType) {
  case SB_TIMES:
    eat(SB_TIMES);
    type = compileFactor();
    checkIntType(type);                 // Phép nhân chỉ áp dụng cho kiểu nguyên
    compileTerm2();
    break;
  case SB_SLASH:
    eat(SB_SLASH);
    type = compileFactor();
    checkIntType(type);                 // Phép chia chỉ áp dụng cho kiểu nguyên
    compileTerm2();
    break;
  /* Nhánh epsilon: kiểm tra lookAhead thuộc tập FOLLOW(Term2) */
  case SB_PLUS:
  case SB_MINUS:
  case KW_TO:
  case KW_DO:
  case SB_RPAR:
  case SB_COMMA:
  case SB_EQ:
  case SB_NEQ:
  case SB_LE:
  case SB_LT:
  case SB_GE:
  case SB_GT:
  case SB_RSEL:
  case SB_SEMICOLON:
  case KW_END:
  case KW_ELSE:
  case KW_THEN:
    break;
  default:
    error(ERR_INVALID_TERM, lookAhead->lineNo, lookAhead->colNo);
  }
}

/* Phân tích nhân tử (Factor - đơn vị nhỏ nhất trong biểu thức) và trả về kiểu của nó:
 *   Factor ::= <Number> | <Char> | <ConstantIdent> | <VarIdent><Indexes>
 *            | <ParamIdent> | <FuncIdent><Arguments>
 */
Type* compileFactor(void) {
  Object* obj;
  Type* type;

  switch (lookAhead->tokenType) {
  case TK_NUMBER:
    eat(TK_NUMBER);
    type = makeIntType();
    break;
  case TK_CHAR:
    eat(TK_CHAR);
    type = makeCharType();
    break;
  case TK_IDENT:
    eat(TK_IDENT);
    // Kiểm tra định danh đã được khai báo trong bảng ký hiệu
    obj = checkDeclaredIdent(currentToken->string);

    switch (obj->kind) {
    case OBJ_CONSTANT:                  // Tên hằng -> lấy kiểu theo giá trị hằng
      switch (obj->constAttrs->value->type) {
      case TP_INT:
        type = makeIntType();
        break;
      case TP_CHAR:
        type = makeCharType();
        break;
      default:
        break;
      }
      break;
    case OBJ_VARIABLE:                  // Tên biến -> xử lý thêm chỉ số mảng (nếu có)
      type = compileIndexes(obj->varAttrs->type);
      break;
    case OBJ_PARAMETER:                 // Tên tham số
      type = obj->paramAttrs->type;
      break;
    case OBJ_FUNCTION:                  // Lời gọi hàm -> kiểm tra đối số và trả về kiểu hàm
      compileArguments(obj->funcAttrs->paramList);
      type = obj->funcAttrs->returnType;
      break;
    default: 
      error(ERR_INVALID_FACTOR,currentToken->lineNo, currentToken->colNo);
      break;
    }
    break;
  default:
    error(ERR_INVALID_FACTOR, lookAhead->lineNo, lookAhead->colNo);
  }
  
  return type;
}

/* Phân tích chuỗi chỉ số truy cập mảng: { (. <Expression> .) }
 * Kiểm tra kiểu hiện tại phải là mảng, biểu thức chỉ số phải là kiểu nguyên,
 * rồi bóc dần từng chiều mảng để trả về kiểu phần tử cuối cùng.
 */
Type* compileIndexes(Type* arrayType) {
  Type* type = arrayType;
  Type* indexType;
  
  while (lookAhead->tokenType == SB_LSEL) {
    eat(SB_LSEL);
    checkArrayType(type);               // Đảm bảo đang truy cập trên một kiểu mảng
    indexType = compileExpression();
    checkIntType(indexType);            // Chỉ số mảng phải là số nguyên
    eat(SB_RSEL);
    type = type->elementType;           // Đi sâu vào kiểu phần tử của chiều kế tiếp
  }
  return type;
}

/* Hàm điểm vào chính để biên dịch một file mã nguồn KPL.
 * Trả về IO_SUCCESS nếu mở và xử lý xong file, hoặc IO_ERROR nếu không mở được file.
 */
int compile(char *fileName) {
  if (openInputStream(fileName) == IO_ERROR)
    return IO_ERROR;

  // Khởi tạo trạng thái bộ đọc token (nạp trước token đầu tiên vào lookAhead)
  currentToken = NULL;
  lookAhead = getValidToken();

  // Khởi tạo bảng ký hiệu (gồm các kiểu/hàm chuẩn như READI, WRITEI...)
  initSymTab();

  // Bắt đầu phân tích từ nút gốc Program
  compileProgram();

  // In cấu trúc bảng ký hiệu của chương trình sau khi phân tích thành công
  printObject(symtab->program,0);

  // Giải phóng bảng ký hiệu, các token còn lại và đóng file nguồn
  cleanSymTab();

  free(currentToken);
  free(lookAhead);
  closeInputStream();
  return IO_SUCCESS;

}