/* Scanner - Bộ phân tích từ vựng (Lexical Analyzer) cho ngôn ngữ KPL
 * @copyright (c) 2008, Hedspi, Hanoi University of Technology
 * @author Huu-Duc Nguyen
 * @version 1.0
 */

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

#include "reader.h"
#include "charcode.h"
#include "token.h"
#include "error.h"
#include "scanner.h"

/* Các biến toàn cục được quản lý bởi module reader */
extern int lineNo;          // Số dòng hiện tại đang đọc trong file nguồn
extern int colNo;           // Số cột hiện tại đang đọc trong file nguồn
extern int currentChar;     // Ký tự hiện tại đang xét (hoặc EOF nếu hết file)

/* Bảng ánh xạ mã ASCII của ký tự sang nhóm ký tự (CharCode) */
extern CharCode charCodes[];

/***************************************************************/

/* Bỏ qua tất cả các ký tự khoảng trắng liên tiếp (dấu cách, tab, xuống dòng...) */
void skipBlank() {
  while ((currentChar != EOF) && (charCodes[currentChar] == CHAR_SPACE))
    readChar();
}

/* Bỏ qua nội dung chú thích dạng (* ... *).
 * Hàm được gọi sau khi bộ đọc đã đi qua cặp ký tự mở chú thích "(*".
 * Sử dụng máy trạng thái hữu hạn (FSM) gồm 3 trạng thái:
 *   - state = 0: đang ở trong nội dung chú thích bình thường
 *   - state = 1: vừa gặp ký tự '*' (có thể sắp kết thúc chú thích)
 *   - state = 2: vừa gặp ')' ngay sau '*' -> kết thúc chú thích hợp lệ
 */
void skipComment() {
  int state = 0;
  while ((currentChar != EOF) && (state < 2)) {
    switch (charCodes[currentChar]) {
    case CHAR_TIMES:        // Gặp '*' -> chuyển sang trạng thái chờ ')'
      state = 1;
      break;
    case CHAR_RPAR:         // Gặp ')' -> nếu trước đó là '*' thì kết thúc, ngược lại quay về 0
      if (state == 1) state = 2;
      else state = 0;
      break;
    default:                // Ký tự bất kỳ khác -> quay về trạng thái bình thường
      state = 0;
    }
    readChar();
  }
  // Nếu hết file mà chưa gặp "*)" để đóng chú thích -> báo lỗi
  if (state != 2) 
    error(ERR_END_OF_COMMENT, lineNo, colNo);
}

/* Đọc một định danh (identifier) hoặc từ khóa (keyword).
 * Quy tắc: bắt đầu bằng chữ cái, theo sau là chuỗi chữ cái hoặc chữ số.
 * Lưu ý: KPL không phân biệt chữ hoa/thường nên mọi ký tự đều chuyển sang chữ hoa.
 */
Token* readIdentKeyword(void) {
  Token *token = makeToken(TK_NONE, lineNo, colNo);
  int count = 1;

  // Lưu ký tự đầu tiên (đã biết là chữ cái) dưới dạng chữ hoa
  token->string[0] = toupper((char)currentChar);
  readChar();

  // Tiếp tục đọc các chữ cái và chữ số kế tiếp
  while ((currentChar != EOF) && 
	 ((charCodes[currentChar] == CHAR_LETTER) || (charCodes[currentChar] == CHAR_DIGIT))) {
    // Chỉ lưu tối đa MAX_IDENT_LEN ký tự để tránh tràn bộ đệm
    if (count <= MAX_IDENT_LEN) token->string[count++] = toupper((char)currentChar);
    readChar();
  }

  // Nếu độ dài vượt quá giới hạn cho phép -> báo lỗi định danh quá dài
  if (count > MAX_IDENT_LEN) {
    error(ERR_IDENT_TOO_LONG, token->lineNo, token->colNo);
    return token;
  }

  token->string[count] = '\0';

  // Kiểm tra xem chuỗi đọc được có nằm trong bảng từ khóa hay không
  token->tokenType = checkKeyword(token->string);

  // Nếu không phải từ khóa (TK_NONE) thì xác định là định danh (TK_IDENT)
  if (token->tokenType == TK_NONE)
    token->tokenType = TK_IDENT;

  return token;
}

/* Đọc một hằng số nguyên (chuỗi các chữ số liên tiếp) */
Token* readNumber(void) {
  Token *token = makeToken(TK_NUMBER, lineNo, colNo);
  int count = 0;

  while ((currentChar != EOF) && (charCodes[currentChar] == CHAR_DIGIT)) {
    token->string[count++] = (char)currentChar;
    readChar();
  }

  token->string[count] = '\0';
  token->value = atoi(token->string); // Chuyển chuỗi chữ số sang giá trị số nguyên
  return token;
}

/* Đọc một hằng ký tự có dạng 'c'.
 * Hàm được gọi khi currentChar đang là dấu nháy đơn mở '\''.
 */
Token* readConstChar(void) {
  Token *token = makeToken(TK_CHAR, lineNo, colNo);

  // Đọc ký tự bên trong cặp dấu nháy đơn
  readChar();
  if (currentChar == EOF) {
    token->tokenType = TK_NONE;
    error(ERR_INVALID_CONSTANT_CHAR, token->lineNo, token->colNo);
    return token;
  }
    
  token->string[0] = currentChar;
  token->string[1] = '\0';

  // Đọc tiếp để kiểm tra dấu nháy đơn đóng '\''
  readChar();
  if (currentChar == EOF) {
    token->tokenType = TK_NONE;
    error(ERR_INVALID_CONSTANT_CHAR, token->lineNo, token->colNo);
    return token;
  }

  if (charCodes[currentChar] == CHAR_SINGLEQUOTE) {
    readChar();             // Tiêu thụ dấu nháy đơn đóng và chuyển sang ký tự kế tiếp
    return token;
  } else {
    // Không có dấu nháy đơn đóng ngay sau ký tự -> báo lỗi hằng ký tự không hợp lệ
    token->tokenType = TK_NONE;
    error(ERR_INVALID_CONSTANT_CHAR, token->lineNo, token->colNo);
    return token;
  }
}

/* Hàm chính của Scanner: đọc và trả về token tiếp theo trong mã nguồn.
 * Lưu ý: có thể trả về token loại TK_NONE khi gặp lỗi từ vựng.
 */
Token* getToken(void) {
  Token *token;
  int ln, cn;               // Lưu lại vị trí (dòng, cột) bắt đầu cho các token gồm 1-2 ký tự

  if (currentChar == EOF) 
    return makeToken(TK_EOF, lineNo, colNo);

  switch (charCodes[currentChar]) {
  case CHAR_SPACE:          // Khoảng trắng: bỏ qua rồi lấy token tiếp theo
    skipBlank(); return getToken();
  case CHAR_LETTER:         // Chữ cái: đọc định danh hoặc từ khóa
    return readIdentKeyword();
  case CHAR_DIGIT:          // Chữ số: đọc hằng số nguyên
    return readNumber();

  /* Các toán tử và ký hiệu đơn ký tự */
  case CHAR_PLUS: 
    token = makeToken(SB_PLUS, lineNo, colNo);
    readChar(); 
    return token;
  case CHAR_MINUS:
    token = makeToken(SB_MINUS, lineNo, colNo);
    readChar(); 
    return token;
  case CHAR_TIMES:
    token = makeToken(SB_TIMES, lineNo, colNo);
    readChar(); 
    return token;
  case CHAR_SLASH:
    token = makeToken(SB_SLASH, lineNo, colNo);
    readChar(); 
    return token;

  /* Các ký hiệu cần nhìn trước 1 ký tự (lookahead) để phân biệt 1 hay 2 ký tự */
  case CHAR_LT:             // '<' hoặc '<='
    ln = lineNo;
    cn = colNo;
    readChar();
    if ((currentChar != EOF) && (charCodes[currentChar] == CHAR_EQ)) {
      readChar();
      return makeToken(SB_LE, ln, cn);
    } else return makeToken(SB_LT, ln, cn);
  case CHAR_GT:             // '>' hoặc '>='
    ln = lineNo;
    cn = colNo;
    readChar();
    if ((currentChar != EOF) && (charCodes[currentChar] == CHAR_EQ)) {
      readChar();
      return makeToken(SB_GE, ln, cn);
    } else return makeToken(SB_GT, ln, cn);
  case CHAR_EQ:             // '='
    token = makeToken(SB_EQ, lineNo, colNo);
    readChar(); 
    return token;
  case CHAR_EXCLAIMATION:   // '!=' (nếu '!' đứng một mình thì không hợp lệ)
    ln = lineNo;
    cn = colNo;
    readChar();
    if ((currentChar != EOF) && (charCodes[currentChar] == CHAR_EQ)) {
      readChar();
      return makeToken(SB_NEQ, ln, cn);
    } else {
      token = makeToken(TK_NONE, ln, cn);
      error(ERR_INVALID_SYMBOL, ln, cn);
      return token;
    }
  case CHAR_COMMA:          // ','
    token = makeToken(SB_COMMA, lineNo, colNo);
    readChar(); 
    return token;
  case CHAR_PERIOD:         // '.' hoặc '.)' (đóng chỉ số mảng SB_RSEL)
    ln = lineNo;
    cn = colNo;
    readChar();
    if ((currentChar != EOF) && (charCodes[currentChar] == CHAR_RPAR)) {
      readChar();
      return makeToken(SB_RSEL, ln, cn);
    } else return makeToken(SB_PERIOD, ln, cn);
  case CHAR_SEMICOLON:      // ';'
    token = makeToken(SB_SEMICOLON, lineNo, colNo);
    readChar(); 
    return token;
  case CHAR_COLON:          // ':' hoặc ':=' (toán tử gán SB_ASSIGN)
    ln = lineNo;
    cn = colNo;
    readChar();
    if ((currentChar != EOF) && (charCodes[currentChar] == CHAR_EQ)) {
      readChar();
      return makeToken(SB_ASSIGN, ln, cn);
    } else return makeToken(SB_COLON, ln, cn);
  case CHAR_SINGLEQUOTE:    // Hằng ký tự dạng 'c'
    return readConstChar();
  case CHAR_LPAR:           // '(', '(.' (mở chỉ số mảng SB_LSEL), hoặc '(*' (mở chú thích)
    ln = lineNo;
    cn = colNo;
    readChar();

    if (currentChar == EOF) 
      return makeToken(SB_LPAR, ln, cn);

    switch (charCodes[currentChar]) {
    case CHAR_PERIOD:       // '(.' -> ký hiệu mở chỉ số mảng
      readChar();
      return makeToken(SB_LSEL, ln, cn);
    case CHAR_TIMES:        // '(*' -> bắt đầu chú thích, bỏ qua rồi lấy token tiếp theo
      readChar();
      skipComment();
      return getToken();
    default:                // '(' đơn thuần
      return makeToken(SB_LPAR, ln, cn);
    }
  case CHAR_RPAR:           // ')'
    token = makeToken(SB_RPAR, lineNo, colNo);
    readChar(); 
    return token;
  default:                  // Ký tự không thuộc bảng chữ cái của ngôn ngữ -> báo lỗi
    token = makeToken(TK_NONE, lineNo, colNo);
    error(ERR_INVALID_SYMBOL, lineNo, colNo);
    readChar(); 
    return token;
  }
}

/* Lấy token hợp lệ tiếp theo cho Parser.
 * Tự động bỏ qua và giải phóng bộ nhớ các token lỗi (TK_NONE) cho đến khi gặp token hợp lệ.
 */
Token* getValidToken(void) {
  Token *token = getToken();
  while (token->tokenType == TK_NONE) {
    free(token);
    token = getToken();
  }
  return token;
}


/******************************************************************/

/* In thông tin chi tiết của một token theo định dạng "dòng-cột:LOẠI_TOKEN"
 * Dùng để kiểm tra kết quả phân tích từ vựng hoặc gỡ lỗi.
 */
void printToken(Token *token) {

  printf("%d-%d:", token->lineNo, token->colNo);

  switch (token->tokenType) {
  /* Nhóm token đặc biệt và hằng/định danh */
  case TK_NONE: printf("TK_NONE\n"); break;
  case TK_IDENT: printf("TK_IDENT(%s)\n", token->string); break;
  case TK_NUMBER: printf("TK_NUMBER(%s)\n", token->string); break;
  case TK_CHAR: printf("TK_CHAR(\'%s\')\n", token->string); break;
  case TK_EOF: printf("TK_EOF\n"); break;

  /* Nhóm từ khóa (Keywords) */
  case KW_PROGRAM: printf("KW_PROGRAM\n"); break;
  case KW_CONST: printf("KW_CONST\n"); break;
  case KW_TYPE: printf("KW_TYPE\n"); break;
  case KW_VAR: printf("KW_VAR\n"); break;
  case KW_INTEGER: printf("KW_INTEGER\n"); break;
  case KW_CHAR: printf("KW_CHAR\n"); break;
  case KW_ARRAY: printf("KW_ARRAY\n"); break;
  case KW_OF: printf("KW_OF\n"); break;
  case KW_FUNCTION: printf("KW_FUNCTION\n"); break;
  case KW_PROCEDURE: printf("KW_PROCEDURE\n"); break;
  case KW_BEGIN: printf("KW_BEGIN\n"); break;
  case KW_END: printf("KW_END\n"); break;
  case KW_CALL: printf("KW_CALL\n"); break;
  case KW_IF: printf("KW_IF\n"); break;
  case KW_THEN: printf("KW_THEN\n"); break;
  case KW_ELSE: printf("KW_ELSE\n"); break;
  case KW_WHILE: printf("KW_WHILE\n"); break;
  case KW_DO: printf("KW_DO\n"); break;
  case KW_FOR: printf("KW_FOR\n"); break;
  case KW_TO: printf("KW_TO\n"); break;

  /* Nhóm ký hiệu và toán tử (Symbols) */
  case SB_SEMICOLON: printf("SB_SEMICOLON\n"); break;
  case SB_COLON: printf("SB_COLON\n"); break;
  case SB_PERIOD: printf("SB_PERIOD\n"); break;
  case SB_COMMA: printf("SB_COMMA\n"); break;
  case SB_ASSIGN: printf("SB_ASSIGN\n"); break;
  case SB_EQ: printf("SB_EQ\n"); break;
  case SB_NEQ: printf("SB_NEQ\n"); break;
  case SB_LT: printf("SB_LT\n"); break;
  case SB_LE: printf("SB_LE\n"); break;
  case SB_GT: printf("SB_GT\n"); break;
  case SB_GE: printf("SB_GE\n"); break;
  case SB_PLUS: printf("SB_PLUS\n"); break;
  case SB_MINUS: printf("SB_MINUS\n"); break;
  case SB_TIMES: printf("SB_TIMES\n"); break;
  case SB_SLASH: printf("SB_SLASH\n"); break;
  case SB_LPAR: printf("SB_LPAR\n"); break;
  case SB_RPAR: printf("SB_RPAR\n"); break;
  case SB_LSEL: printf("SB_LSEL\n"); break;
  case SB_RSEL: printf("SB_RSEL\n"); break;
  }
}

