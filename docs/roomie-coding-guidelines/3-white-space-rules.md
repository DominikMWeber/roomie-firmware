# 3 White Space Rules
## 3.1 Spaces
Rules:

* Each of the keywords if, while, for, switch, and return shall be followed by one space when there is additional program text on the same line.
* Each of the assignment operators =, +=, -=, *=, /=, %=, &=, |=, ^=, ~=, and != shall always be preceded and followed by one space.
* Each of the binary operators +, -, *, /, %, <, <=, >, >=, ==,!=, <<, >>, &, |, ^, &&, and || shall always be preceded and followed by one space.
* Each of the unary operators +, -, ++, --, ! , and ~, shall be written without a space on the operand side.
* The pointer operators * and & shall be written with white space on each side within declarations but otherwise without a space on the operand side.
* The ? and : characters that comprise the ternary operator shall each always be preceded and followed by one space.
* The structure pointer and structure member operators (-> and ., respectively) shall always be without surrounding spaces.
* The left and right brackets of the array subscript operator ([ and ]) shall be without surrounding spaces, except as required by another white space rule.
* Expressions within parentheses shall always have no spaces adjacent to the left and right parenthesis characters.
* The left and right parentheses of the function call operator shall always be without surrounding spaces, except that the function declaration shall feature one space between the function name and the left parenthesis to allow that one particular mention of the function name to be easily located.
* Except when at the end of a line, each comma separating function parameters shall always be followed by one space.
* Each semicolon separating the elements of a for statement shall always be followed by one space.
* Each semicolon shall follow the statement it terminates without a preceding space

Reasoning: In source code, the placement of white space is as important as the placement of text. Good use of white space reduces eyestrain and increases the ability of programmers and reviewers of the code to spot potential bugs.

Enforcement: These rules shall be followed by programmers as they work as well as reinforced via a code beautifier, e.g., GNU Indent.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.

## 3.2 Alignment
Rules:

* The names of variables within a series of declarations shall have their first characters aligned.
* The names of struct and union members shall have their first characters aligned.
* The assignment operators within a block of adjacent assignment statements shall be aligned.
* The # in a preprocessor directive shall always be located at the start of a line, though the directives themselves may be indented within a #if or #ifdef sequence.

Reasoning: Visual alignment emphasizes similarity. A series of consecutive lines each containing a variable declaration is easily seen and understood as a block of related lines of code. Blank lines and differing alignments should be used as appropriate to visually separate and distinguish unrelated blocks of code that happen to be located in proximity.

Enforcement: These rules shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.

## 3.3 Blank Lines
Rules:

* No line of code shall contain more than one statement.
* There shall be a blank line before and after each natural block of code. Examples of natural blocks of code are loops, if…else and switch statements, and consecutive declarations. * Each source file shall terminate with a comment marking the end of file followed by a blank line.

Reasoning: Appropriate placement of white space provides visual separation and thus makes code easier to read and understand, just as the white space areas between paragraphs of this coding standard aid readability. Clearly marking the end of a file is important for human reviewers looking at printouts and the blank line following may be required by some older compilers.

Enforcement: These rules shall be enforced during code reviews or by AI tools.

Relevance for AI tools: AI tools shall code according to this rule. AI tools shall check exisiting code against violations if asked to do so.
