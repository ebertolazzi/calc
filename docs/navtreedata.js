/*
 @licstart  The following is the entire license notice for the JavaScript code in this file.

 The MIT License (MIT)

 Copyright (C) 1997-2020 by Dimitri van Heesch

 Permission is hereby granted, free of charge, to any person obtaining a copy of this software
 and associated documentation files (the "Software"), to deal in the Software without restriction,
 including without limitation the rights to use, copy, modify, merge, publish, distribute,
 sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all copies or
 substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING
 BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM,
 DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

 @licend  The above is the entire license notice for the JavaScript code in this file
*/
var NAVTREE =
[
  [ "Calculator", "index.html", [
    [ "Calculator — a C++20 expression evaluator", "index.html", "index" ],
    [ "User guide", "user_guide.html", [
      [ "Including the library", "user_guide.html#ug_include", null ],
      [ "Creating an evaluator", "user_guide.html#ug_create", null ],
      [ "Evaluating strings", "user_guide.html#ug_eval", [
        [ "Exceptions: <span class=\"tt\">eval()</span>", "user_guide.html#ug_eval_exc", null ],
        [ "Return code: <span class=\"tt\">parse()</span>", "user_guide.html#ug_eval_parse", null ],
        [ "Several expressions", "user_guide.html#ug_multi", null ],
        [ "Conditions", "user_guide.html#ug_conditions", null ]
      ] ],
      [ "Variables", "user_guide.html#ug_variables", [
        [ "Constants", "user_guide.html#ug_constants", null ]
      ] ],
      [ "Indexed variables", "user_guide.html#ug_indexed", null ],
      [ "Functions", "user_guide.html#ug_functions", null ],
      [ "Functions defined in the input", "user_guide.html#ug_langfun", null ],
      [ "Reading input files", "user_guide.html#ug_files", [
        [ "Including other files", "user_guide.html#ug_include_files", null ],
        [ "Collected diagnostics", "user_guide.html#ug_diagnostics", null ]
      ] ],
      [ "Inspecting and saving the state", "user_guide.html#ug_print", null ],
      [ "An interactive calculator", "user_guide.html#ug_repl", null ],
      [ "Custom number types", "user_guide.html#ug_types", null ]
    ] ],
    [ "Language reference", "syntax.html", [
      [ "Grammar", "syntax.html#syn_grammar", null ],
      [ "Operators", "syntax.html#syn_operators", null ],
      [ "Conditional expression", "syntax.html#syn_if", null ],
      [ "Numbers", "syntax.html#syn_numbers", null ],
      [ "Names", "syntax.html#syn_identifiers", null ],
      [ "Constants", "syntax.html#syn_constants", null ],
      [ "Predefined functions", "syntax.html#syn_functions", null ],
      [ "Functions defined in the language", "syntax.html#syn_userfun", null ],
      [ "Directives in files", "syntax.html#syn_directives", null ],
      [ "Errors", "syntax.html#syn_errors", null ]
    ] ],
    [ "Build and integration", "building.html", [
      [ "Requirements", "building.html#bld_req", null ],
      [ "Rake tasks", "building.html#bld_rake", null ],
      [ "Plain CMake", "building.html#bld_cmake", [
        [ "Options", "building.html#bld_options", null ]
      ] ],
      [ "Using calc in your project", "building.html#bld_use", null ],
      [ "Tests", "building.html#bld_tests", null ],
      [ "Documentation", "building.html#bld_docs", null ]
    ] ],
    [ "Migrating from 5.x", "migration.html", [
      [ "Build", "migration.html#mig_build", null ],
      [ "Source compatibility", "migration.html#mig_source", null ],
      [ "Behaviour changes", "migration.html#mig_behaviour", null ],
      [ "Precedence", "migration.html#mig_precedence", null ]
    ] ],
    [ "Changelog", "changelog.html", [
      [ "6.0.0 — 2026-12-24", "changelog.html#autotoc_md6", [
        [ "Added", "changelog.html#autotoc_md7", null ],
        [ "Changed", "changelog.html#autotoc_md8", null ],
        [ "Fixed", "changelog.html#autotoc_md9", null ]
      ] ],
      [ "5.1 — 2009", "changelog.html#autotoc_md10", null ]
    ] ],
    [ "Namespaces", "namespaces.html", [
      [ "Namespace List", "namespaces.html", "namespaces_dup" ],
      [ "Namespace Members", "namespacemembers.html", [
        [ "All", "namespacemembers.html", null ],
        [ "Functions", "namespacemembers_func.html", null ],
        [ "Variables", "namespacemembers_vars.html", null ],
        [ "Enumerations", "namespacemembers_enum.html", null ]
      ] ]
    ] ],
    [ "Concepts", "concepts.html", "concepts" ],
    [ "Classes", "annotated.html", [
      [ "Class List", "annotated.html", "annotated_dup" ],
      [ "Class Index", "classes.html", null ],
      [ "Class Hierarchy", "hierarchy.html", "hierarchy" ],
      [ "Class Members", "functions.html", [
        [ "All", "functions.html", null ],
        [ "Functions", "functions_func.html", null ],
        [ "Variables", "functions_vars.html", null ],
        [ "Typedefs", "functions_type.html", null ],
        [ "Related Symbols", "functions_rela.html", null ]
      ] ]
    ] ],
    [ "Files", "files.html", [
      [ "File List", "files.html", "files_dup" ],
      [ "File Members", "globals.html", [
        [ "All", "globals.html", null ],
        [ "Macros", "globals_defs.html", null ]
      ] ]
    ] ]
  ] ]
];

var NAVTREEINDEX =
[
"annotated.html",
"syntax.html"
];

const SYNCONMSG = 'click to disable panel synchronization';
const SYNCOFFMSG = 'click to enable panel synchronization';
const LISTOFALLMEMBERS = 'List of all members';