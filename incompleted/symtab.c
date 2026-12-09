/* Symbol Table - Module quản lý Bảng ký hiệu (Symbol Table) cho ngôn ngữ KPL:
 *   - Quản lý kiểu dữ liệu (Type) và giá trị hằng (ConstantValue).
 *   - Khởi tạo, tra cứu và giải phóng các đối tượng (Object) cùng phạm vi (Scope).
 *   - Khởi tạo các hàm/thủ tục chuẩn toàn cục (READI, READC, WRITEI, WRITEC, WRITELN).
 * @copyright (c) 2008, Hedspi, Hanoi University of Technology
 * @author Huu-Duc Nguyen
 * @version 1.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "symtab.h"
#include "error.h"

/* Khai báo trước các hàm giải phóng bộ nhớ (có gọi chéo nhau) */
void freeObject(Object* obj);
void freeScope(Scope* scope);
void freeObjectList(ObjectNode *objList);
void freeReferenceList(ObjectNode *objList);

/* Bảng ký hiệu toàn cục và 2 đối tượng kiểu cơ bản dùng chung */
SymTab* symtab;
Type* intType;
Type* charType;

/******************* Tiện ích xử lý Kiểu (Type utilities) ******************************/

/* Cấp phát và tạo kiểu số nguyên (TP_INT) */
Type* makeIntType(void) {
  Type* type = (Type*) malloc(sizeof(Type));
  type->typeClass = TP_INT;
  return type;
}

/* Cấp phát và tạo kiểu ký tự (TP_CHAR) */
Type* makeCharType(void) {
  Type* type = (Type*) malloc(sizeof(Type));
  type->typeClass = TP_CHAR;
  return type;
}

/* Cấp phát và tạo kiểu mảng (TP_ARRAY) gồm `arraySize` phần tử kiểu `elementType` */
Type* makeArrayType(int arraySize, Type* elementType) {
  Type* type = (Type*) malloc(sizeof(Type));
  type->typeClass = TP_ARRAY;
  type->arraySize = arraySize;
  type->elementType = elementType;
  return type;
}

/* Tạo bản sao độc lập (deep copy) của một Type (đệ quy nếu là mảng nhiều chiều) */
Type* duplicateType(Type* type) {
  Type* resultType = (Type*) malloc(sizeof(Type));
  resultType->typeClass = type->typeClass;
  if (type->typeClass == TP_ARRAY) {
    resultType->arraySize = type->arraySize;
    resultType->elementType = duplicateType(type->elementType);
  }
  return resultType;
}

/* So sánh tương đương cấu trúc giữa 2 kiểu dữ liệu.
 * Trả về 1 nếu giống nhau, 0 nếu khác nhau.
 * Với mảng: phải cùng kích thước và kiểu phần tử cũng phải giống nhau.
 */
int compareType(Type* type1, Type* type2) {
  if (type1->typeClass == type2->typeClass) {
    if (type1->typeClass == TP_ARRAY) {
      if (type1->arraySize == type2->arraySize)
	return compareType(type1->elementType, type2->elementType);
      else return 0;
    } else return 1;
  } else return 0;
}

/* Giải phóng bộ nhớ của một cấu trúc Type (đệ quy giải phóng elementType nếu là mảng) */
void freeType(Type* type) {
  switch (type->typeClass) {
  case TP_INT:
  case TP_CHAR:
    free(type);
    break;
  case TP_ARRAY:
    freeType(type->elementType);
    freeType(type);
    break;
  }
}

/******************* Tiện ích xử lý Hằng (Constant utility) ******************************/

/* Tạo giá trị hằng kiểu nguyên */
ConstantValue* makeIntConstant(int i) {
  ConstantValue* value = (ConstantValue*) malloc(sizeof(ConstantValue));
  value->type = TP_INT;
  value->intValue = i;
  return value;
}

/* Tạo giá trị hằng kiểu ký tự */
ConstantValue* makeCharConstant(char ch) {
  ConstantValue* value = (ConstantValue*) malloc(sizeof(ConstantValue));
  value->type = TP_CHAR;
  value->charValue = ch;
  return value;
}

/* Tạo bản sao của một giá trị hằng ConstantValue */
ConstantValue* duplicateConstantValue(ConstantValue* v) {
  ConstantValue* value = (ConstantValue*) malloc(sizeof(ConstantValue));
  value->type = v->type;
  if (v->type == TP_INT) 
    value->intValue = v->intValue;
  else
    value->charValue = v->charValue;
  return value;
}

/******************* Tiện ích Đối tượng & Phạm vi (Object utilities) ******************************/

/* Tạo một phạm vi (Scope) mới:
 *   - owner: đối tượng sở hữu phạm vi này (Program, Function hoặc Procedure)
 *   - outer: con trỏ tới phạm vi bao ngoài trực tiếp (NULL nếu là Program)
 */
Scope* createScope(Object* owner, Scope* outer) {
  Scope* scope = (Scope*) malloc(sizeof(Scope));
  scope->objList = NULL;
  scope->owner = owner;
  scope->outer = outer;
  return scope;
}

/* Tạo đối tượng chương trình (OBJ_PROGRAM), gắn vào symtab->program và khởi tạo phạm vi gốc */
Object* createProgramObject(char *programName) {
  Object* program = (Object*) malloc(sizeof(Object));
  strcpy(program->name, programName);
  program->kind = OBJ_PROGRAM;
  program->progAttrs = (ProgramAttributes*) malloc(sizeof(ProgramAttributes));
  program->progAttrs->scope = createScope(program,NULL);
  symtab->program = program;

  return program;
}

/* Tạo đối tượng hằng số (OBJ_CONSTANT) */
Object* createConstantObject(char *name) {
  Object* obj = (Object*) malloc(sizeof(Object));
  strcpy(obj->name, name);
  obj->kind = OBJ_CONSTANT;
  obj->constAttrs = (ConstantAttributes*) malloc(sizeof(ConstantAttributes));
  return obj;
}

/* Tạo đối tượng kiểu do người dùng định nghĩa (OBJ_TYPE) */
Object* createTypeObject(char *name) {
  Object* obj = (Object*) malloc(sizeof(Object));
  strcpy(obj->name, name);
  obj->kind = OBJ_TYPE;
  obj->typeAttrs = (TypeAttributes*) malloc(sizeof(TypeAttributes));
  return obj;
}

/* Tạo đối tượng biến (OBJ_VARIABLE), lưu lại phạm vi nơi biến được khai báo */
Object* createVariableObject(char *name) {
  Object* obj = (Object*) malloc(sizeof(Object));
  strcpy(obj->name, name);
  obj->kind = OBJ_VARIABLE;
  obj->varAttrs = (VariableAttributes*) malloc(sizeof(VariableAttributes));
  obj->varAttrs->scope = symtab->currentScope;
  return obj;
}

/* Tạo đối tượng hàm (OBJ_FUNCTION) với danh sách tham số rỗng và phạm vi con mới */
Object* createFunctionObject(char *name) {
  Object* obj = (Object*) malloc(sizeof(Object));
  strcpy(obj->name, name);
  obj->kind = OBJ_FUNCTION;
  obj->funcAttrs = (FunctionAttributes*) malloc(sizeof(FunctionAttributes));
  obj->funcAttrs->paramList = NULL;
  obj->funcAttrs->scope = createScope(obj, symtab->currentScope);
  return obj;
}

/* Tạo đối tượng thủ tục (OBJ_PROCEDURE) với danh sách tham số rỗng và phạm vi con mới */
Object* createProcedureObject(char *name) {
  Object* obj = (Object*) malloc(sizeof(Object));
  strcpy(obj->name, name);
  obj->kind = OBJ_PROCEDURE;
  obj->procAttrs = (ProcedureAttributes*) malloc(sizeof(ProcedureAttributes));
  obj->procAttrs->paramList = NULL;
  obj->procAttrs->scope = createScope(obj, symtab->currentScope);
  return obj;
}

/* Tạo đối tượng tham số hình thức (OBJ_PARAMETER):
 *   - kind:  PARAM_VALUE (tham trị) hoặc PARAM_REFERENCE (tham biến)
 *   - owner: hàm hoặc thủ tục sở hữu tham số này
 */
Object* createParameterObject(char *name, enum ParamKind kind, Object* owner) {
  Object* obj = (Object*) malloc(sizeof(Object));
  strcpy(obj->name, name);
  obj->kind = OBJ_PARAMETER;
  obj->paramAttrs = (ParameterAttributes*) malloc(sizeof(ParameterAttributes));
  obj->paramAttrs->kind = kind;
  obj->paramAttrs->function = owner;
  return obj;
}

/* Giải phóng toàn bộ bộ nhớ của một Object cùng các thuộc tính tương ứng theo `obj->kind` */
void freeObject(Object* obj) {
  switch (obj->kind) {
  case OBJ_CONSTANT:
    free(obj->constAttrs->value);
    free(obj->constAttrs);
    break;
  case OBJ_TYPE:
    free(obj->typeAttrs->actualType);
    free(obj->typeAttrs);
    break;
  case OBJ_VARIABLE:
    free(obj->varAttrs->type);
    free(obj->varAttrs);
    break;
  case OBJ_FUNCTION:
    // Chỉ giải phóng các node của paramList (tránh giải phóng trùng vì tham số cũng nằm trong scope->objList)
    freeReferenceList(obj->funcAttrs->paramList); //Chỉ giải phóng các node tham chiếu, không giải phóng đối tượng a, b.
    freeType(obj->funcAttrs->returnType);
    freeScope(obj->funcAttrs->scope); //freeScope() giải phóng các đối tượng thực tế a, b và những biến cục bộ.
    free(obj->funcAttrs);
    break;
  case OBJ_PROCEDURE:
    // Tương tự hàm: paramList chỉ giữ tham chiếu, đối tượng thực được giải phóng qua freeScope
    freeReferenceList(obj->procAttrs->paramList);
    freeScope(obj->procAttrs->scope);
    free(obj->procAttrs);
    break;
  case OBJ_PROGRAM:
    freeScope(obj->progAttrs->scope);
    free(obj->progAttrs);
    break;
  case OBJ_PARAMETER:
    freeType(obj->paramAttrs->type);
    free(obj->paramAttrs);
  }
  free(obj);
}

/* Giải phóng một Scope cùng toàn bộ các Object được khai báo bên trong nó */
void freeScope(Scope* scope) {
  freeObjectList(scope->objList);
  free(scope);
}

/* Giải phóng toàn bộ danh sách liên kết: giải phóng CẢ Object bên trong lẫn các node */
void freeObjectList(ObjectNode *objList) {
  ObjectNode* list = objList;

  while (list != NULL) {
    ObjectNode* node = list;
    list = list->next;
    freeObject(node->object);
    free(node);
  }
}

/* Chỉ giải phóng các node của danh sách liên kết, KHÔNG giải phóng Object mà node trỏ tới.
 * Dùng cho paramList để tránh giải phóng bộ nhớ 2 lần (double-free) khi đã giải phóng scope->objList.
 */
void freeReferenceList(ObjectNode *objList) {
  ObjectNode* list = objList;

  while (list != NULL) {
    ObjectNode* node = list;
    list = list->next;
    free(node);
  }
}

/* Thêm một Object vào cuối danh sách liên kết `objList` (giữ đúng thứ tự khai báo) */
void addObject(ObjectNode **objList, Object* obj) {
  ObjectNode* node = (ObjectNode*) malloc(sizeof(ObjectNode));
  node->object = obj;
  node->next = NULL;
  if ((*objList) == NULL) 
    *objList = node;
  else {
    ObjectNode *n = *objList;
    while (n->next != NULL) 
      n = n->next;
    n->next = node;
  }
}

/* Tìm kiếm tuyến tính một Object theo tên trong danh sách `objList`.
 * Trả về con trỏ Object nếu khớp tên, hoặc NULL nếu không tìm thấy.
 */
Object* findObject(ObjectNode *objList, char *name) {
  while (objList != NULL) {
    if (strcmp(objList->object->name, name) == 0) 
      return objList->object;
    else objList = objList->next;
  }
  return NULL;
}

/******************* Quản lý bảng ký hiệu & phạm vi (others) ******************************/

/* Khởi tạo bảng ký hiệu toàn cục và nạp sẵn 5 hàm/thủ tục nhập xuất chuẩn của KPL:
 *   - READC() : CHAR            (đọc 1 ký tự)
 *   - READI() : INTEGER         (đọc 1 số nguyên)
 *   - WRITEI(i : INTEGER)       (in 1 số nguyên)
 *   - WRITEC(ch : CHAR)         (in 1 ký tự)
 *   - WRITELN()                 (xuống dòng)
 */
void initSymTab(void) {
  Object* obj;
  Object* param;

  symtab = (SymTab*) malloc(sizeof(SymTab));
  symtab->globalObjectList = NULL;
  
  obj = createFunctionObject("READC");
  obj->funcAttrs->returnType = makeCharType();
  addObject(&(symtab->globalObjectList), obj);

  obj = createFunctionObject("READI");
  obj->funcAttrs->returnType = makeIntType();
  addObject(&(symtab->globalObjectList), obj);

  obj = createProcedureObject("WRITEI");
  param = createParameterObject("i", PARAM_VALUE, obj);
  param->paramAttrs->type = makeIntType();
  addObject(&(obj->procAttrs->paramList),param);
  addObject(&(symtab->globalObjectList), obj);

  obj = createProcedureObject("WRITEC");
  param = createParameterObject("ch", PARAM_VALUE, obj);
  param->paramAttrs->type = makeCharType();
  addObject(&(obj->procAttrs->paramList),param);
  addObject(&(symtab->globalObjectList), obj);

  obj = createProcedureObject("WRITELN");
  addObject(&(symtab->globalObjectList), obj);

  // Khởi tạo 2 kiểu cơ bản dùng chung
  intType = makeIntType();
  charType = makeCharType();
}

/* Giải phóng toàn bộ bảng ký hiệu, danh sách đối tượng toàn cục và 2 kiểu cơ bản */
void cleanSymTab(void) {
  freeObject(symtab->program);
  freeObjectList(symtab->globalObjectList);
  free(symtab);
  freeType(intType);
  freeType(charType);
}

/* Vào một khối/phạm vi mới: đặt `currentScope` trỏ tới `scope` */
void enterBlock(Scope* scope) {
  symtab->currentScope = scope;
}

/* Thoát khỏi khối/phạm vi hiện tại: quay về phạm vi bao ngoài (`outer`) */
void exitBlock(void) {
  symtab->currentScope = symtab->currentScope->outer;
}

/* Đăng ký một đối tượng mới khai báo vào phạm vi hiện tại (`currentScope->objList`).
 * Riêng với tham số (OBJ_PARAMETER): ngoài việc thêm vào scope hiện tại để tra cứu bên trong thân,
 * còn được thêm vào `paramList` của hàm/thủ tục chủ sở hữu để kiểm tra đối số khi gọi.
 */
void declareObject(Object* obj) {
  if (obj->kind == OBJ_PARAMETER) {
    Object* owner = symtab->currentScope->owner;
    switch (owner->kind) {
    case OBJ_FUNCTION:
      addObject(&(owner->funcAttrs->paramList), obj);
      break;
    case OBJ_PROCEDURE:
      addObject(&(owner->procAttrs->paramList), obj);
      break;
    default:
      break;
    }
  }
 
  addObject(&(symtab->currentScope->objList), obj);
}


