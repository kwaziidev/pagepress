# Runs at build time to embed web/index.html, web/app.css, web/app.js
# into a generated C header.
if(NOT DEFINED ASSET_DIR OR NOT DEFINED OUTPUT)
  message(FATAL_ERROR "ASSET_DIR and OUTPUT are required")
endif()

function(escape_c_string out_var filename)
  file(READ "${ASSET_DIR}/${filename}" content)
  string(REPLACE "\\" "\\\\" content "${content}")
  string(REPLACE "\"" "\\\"" content "${content}")
  string(REPLACE "\n" "\\n\"\n    \"" content "${content}")
  set(${out_var} "${content}" PARENT_SCOPE)
endfunction()

escape_c_string(html index.html)
escape_c_string(css app.css)
escape_c_string(js app.js)

file(WRITE "${OUTPUT}"
"/* Generated from web/ by cmake/embed_assets.cmake. Do not edit. */\n"
"#ifndef EMBEDDED_ASSETS_H\n"
"#define EMBEDDED_ASSETS_H\n\n"
"static const char ASSET_INDEX_HTML[] =\n"
"    \"${html}\";\n\n"
"static const char ASSET_APP_CSS[] =\n"
"    \"${css}\";\n\n"
"static const char ASSET_APP_JS[] =\n"
"    \"${js}\";\n\n"
"#endif\n")
