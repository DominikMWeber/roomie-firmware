# 1 General Rules
## 1.1 Line Widths
Rules:

* The width of all lines in a program shall be limited to a maximum of 80 characters.

Reasoning: From time-to-time, peer reviews and other code examinations are conducted on printed pages. To be useful, such print-outs must be free of distracting line wraps as well as missing (i.e., past the right margin) characters. Line width rules also ease on-screen side-by-side code differencing.

Enforcement: This rule shall be enforced by an automated formatter in the IDE (e.g. clang-format in VS Code).

Relevance for AI tools: AI tools shall check exisiting code against violations if asked to do so.

## 1.2 Braces
Rules:

* Braces shall always surround the blocks of code (a.k.a., compound statements), following if, else, switch, while, do, and for statements; single statements and empty statements following these keywords shall also always be surrounded by braces.
* Each left brace ({) shall appear by itself on the line below the start of the block it opens. The corresponding right brace (}) shall appear by itself in the same position the appropriate number of lines later in the file.

Reasoning: There is considerable risk associated with the presence of empty statements and single statements that are not surrounded by braces. Code constructs like this are often associated with bugs when nearby code is changed or commented out. This risk is entirely eliminated by the consistent use of braces. The placement of the left brace on the following line allows for easy visual checking for the corresponding right brace. 

Enforcement: The presence of a left brace after each if, else, switch, while, do, and for shall be enforced by an automated tool. The same tool or another (such as a code beautifier) shall be used to enforce the alignment of braces.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.

## 1.3 Parentheses
Rules:

* Do not rely on C’s operator precedence rules, as they may not be obvious to those who maintain the code. To aid clarity, use parentheses (and/or break long statements into multiple lines of code) to ensure proper execution order within a sequence of operations.
* Unless it is a single identifier or constant, each operand of the logical AND (&&) and logical OR (||) operators shall be surrounded by parentheses.

Reasoning: The syntax of the C programming language has many operators. The precedence rules that dictate which operators are evaluated before which others are complicated—with over a dozen priority levels—and not always obvious to all programmers. When in doubt it’s better to be explicit about what you hope the compiler will do with your calculations.

Enforcement: These rules shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.

## 1.4 Common Abbreviations
Rules:

* Abbreviations and acronyms should generally be avoided unless their meanings are widely and consistently understood in the engineering community.
* A table of project-specific abbreviations and acronyms shall be maintained in a version-controlled document.

Reasoning: Programmers too readily use cryptic abbreviations and acronyms in their code (and in their resumes!). Just because you know what ZYZGXL means today doesn’t mean the programmer(s) who have to read/maintain/port your code will later be able to make sense of your cryptic names that reference it.

Enforcement: These rules shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code and comments against violations if asked to do so.

## 1.5 Casts
Rules:

* Each cast shall feature an associated comment describing how the code ensures proper behavior across the range of possible values on the right side.

Reasoning: Casting is dangerous. In the example above, unsigned 16-bit “sample” can hold larger positive values than a signed 16-bit integer. In that case, the absolute value will be incorrect as well. Thus there is a possible overflow if int is only 16-bits, which the ISO C standard permits.

Enforcement: This rule shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code and comments against violations if asked to do so.

## 1.6 Keywords to Avoid
Rules:

* The *auto* keyword shall not be used.
* The *register* keyword shall not be used.
* It is a preferred practice to avoid all use of the *goto* keyword. If goto is used it shall only jump to a label declared later in the same or an enclosing block.
* It is a preferred practice to avoid all use of the *continue* keyword.

Reasoning: The auto keyword is an unnecessary historical feature of the language. The register keyword presumes the programmer is smarter than the compiler. There is no compelling reason to use either of these keywords in modern programming practice. 

The keywords goto and continue still serve purposes in the language, but their use too often results in spaghetti code. In particular, the use of goto to make jumps orthogonal to the ordinary control flows of the structured programming paradigm is problematic. The occasional use of goto to handle an exceptional circumstance is acceptable if it simplifies and clarifies the code.

Enforcement: The presence of forbidden keywords in new or modified source code shall be detected and reported via an automated tool at each build. To the extent that the use of goto or continue is permitted, code reviewers should investigate alternative code structures to improve code maintainability and readability.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code and comments against violations if asked to do so.

## 1.8 Keywords to Frequent
Rules:

* The *static* keyword shall be used to declare all functions and variables that do not need to be visible outside of the module in which they are declared.
* The *const* keyword shall be used whenever appropriate. Examples include:
    * To declare variables that should not be changed after initialization,
    * To define call-by-reference function parameters that should not be modified (e.g., char const * param),
    * To define fields in a struct or union that should not be modified (e.g., in a struct overlay for memory-mapped I/O peripheral registers), and
    * As a strongly typed alternative to #define for numerical constants.
* The *volatile* keyword shall be used whenever appropriate. Examples include:
    * To declare a global variable accessible (by current use or scope) by any interrupt service routine
    * To declare a global variable accessible (by current use or scope) by two or more threads, 
    * To declare a pointer to a memory-mapped I/O peripheral register set (e.g., timer_t volatile * const p_timer), and
    * To declare a delay loop counter.

Reasoning: C’s static keyword has several meanings. At the module-level, global variables and functions declared static are protected from external use. Heavyhanded use of static in this way thus decreases coupling between modules. The const and volatile keywords are even more important. The upside of using const as much as possible is compiler-enforced protection from unintended writes to data that should be read-only. Proper use of volatile eliminates a whole class of difficult-to-detect bugs by preventing compiler optimizations that would eliminate requested reads or writes to variables or registers.

Enforcement: These rules shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.

## 1.9 Naming of Private Functions
Rules:

* Private functions (functions only used within their own module) shall be declared *static* (see 1.8).
* Private functions shall be named in lower snake_case, starting with the same module prefix as the module's public functions (e.g., *btn_drv_init_mutex()* in btn_drv.c, next to the public *btn_drv_open()*).
* The names of private functions shall neither begin nor end with an underscore (e.g., not *_audio_stream_rx_reset()* or *pcm1808_drv_configure_i2s_()*). The same applies to *static* variables at file scope.

Reasoning: A single naming scheme makes it obvious at a glance which module a function belongs to, and *static* alone already marks a function as private, so an additional underscore marker carries no information. Moreover, the C standard (C11, section 7.1.3) reserves all identifiers that begin with an underscore at file scope for the implementation (compiler and standard library); a *static* function or variable named this way is therefore technically a reserved identifier, even if it usually compiles.

Enforcement: These rules shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.
