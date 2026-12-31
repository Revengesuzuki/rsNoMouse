# Counts three made-up walks whose result is known.
set(here "${CMAKE_CURRENT_BINARY_DIR}/measure")
file(REMOVE_RECURSE "${here}")
file(MAKE_DIRECTORY "${here}/walks")
configure_file("${SOURCE}/tests/example.json" "${here}/walks/P01-1.json" COPYONLY)
configure_file("${SOURCE}/tests/example.json" "${here}/walks/P02-1.json" COPYONLY)
file(WRITE "${here}/walks/P04-1.json" "{\"format\":1,\"program\":\"x.exe\",\"problem\":\"no window\",\"window\":[0,0,0,0]}")

macro(measure wanted text)
  execute_process(COMMAND "${PYTHON}" "${SOURCE}/tests/measure.py" ${ARGN} WORKING_DIRECTORY "${here}" OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE code)
  string(REPLACE "\r" "" out "${out}${err}")
  if(NOT code EQUAL ${wanted} OR NOT out MATCHES "${text}")
    message(SEND_ERROR "exit code ${code}, expected ${wanted} and \"${text}\": ${ARGN}\n${out}")
  endif()
endmacro()

measure(0 "" form "${TOOL}" walks form.csv)
measure(1 "is there already" form "${TOOL}" walks form.csv)
measure(1 "line 2: the answer must be right, wrong or open" count "${TOOL}" walks form.csv 5)
file(READ "${here}/form.csv" form)
string(REPLACE "\r" "" form "${form}")
# Both faults of the first walk are right, one of the second is not.
string(REGEX REPLACE "(P01-1,[12],[^\n]*),,\n" "\\1,right,seen in the source\n" form "${form}")
string(REGEX REPLACE "(P02-1,1,[^\n]*),,\n" "\\1,Wrong,Ctrl+R in the source\n" form "${form}")
file(WRITE "${here}/half.csv" "${form}")
measure(1 "line 5: the answer must be" count "${TOOL}" walks half.csv 5)
string(REGEX REPLACE "(P02-1,2,[^\n]*),,\n" "\\1,right,\n" bare "${form}")
file(WRITE "${here}/bare.csv" "${bare}")
measure(1 "line 5: the proof is missing" count "${TOOL}" walks bare.csv 5)
string(REGEX REPLACE "(P02-1,2,[^\n]*),,\n" "\\1,right,seen in the source\n" form "${form}")
file(WRITE "${here}/full.csv" "${form}")
measure(0 "no walk was saved        2\nnot checked .exit 2.     1\nno fault .exit 0.        0\nwith a fault .exit 1.    2\n" count "${TOOL}" walks full.csv 5)
measure(0 "windows with a wrong fault: 1 of 2, 95% upper bound 97.5%\nof these with nothing right in them: 0\n" count "${TOOL}" walks full.csv 5)
measure(0 "unreachable        2      1      1     0         2\ntrap               0      0      0     0         0\nno name            2      2      0     0         2\nno focus sign      0      0      0     0         0\n\ngoal missed" count "${TOOL}" walks full.csv 5)
measure(1 "only 2 programs were drawn" count "${TOOL}" walks full.csv 2)
file(REMOVE "${here}/walks/P02-1.json")
measure(1 "not in the walks: P02-1 line 1" count "${TOOL}" walks full.csv 5)

# A button without a focus sign is only a warning, so a window can have one and still end with 2. The main number leaves such a window out.
set(blind [[{"format":1,"program":"x.exe","title":"Blind","window":[0,0,800,800],"elements":[
{"type":"Window","name":"Blind","rect":[0,0,800,800]},
{"parent":0,"type":"Button","name":"One","rect":[0,0,30,24],"focusable":true,"clickable":true},
{"parent":0,"type":"Button","name":"Two","rect":[40,0,30,24],"focusable":true,"clickable":true}],
"picture":{"at":[0,0,100,100],"busy":"CELLS"},"start":{},"steps":[{"key":"Tab","uia":1,"came":9},{"key":"Tab","uia":2,"came":0,"went":9},{"key":"Tab","uia":1,"came":9,"went":0},
{"key":"Shift+Tab","uia":2,"came":0,"went":9},{"key":"Shift+Tab","uia":1,"came":9,"went":0},{"key":"Shift+Tab","uia":2,"came":0,"went":9}]}]])
string(REPEAT "f" 2500 busy)
string(REPLACE "CELLS" "${busy}" blind "${blind}")
file(WRITE "${here}/half/P01-1.json" "${blind}")
configure_file("${SOURCE}/tests/example.json" "${here}/half/P02-1.json" COPYONLY)
measure(0 "" form "${TOOL}" half two.csv)
file(READ "${here}/two.csv" form)
string(REPLACE "\r" "" form "${form}")
string(REGEX REPLACE "(P01-1,1,no focus sign,[^\n]*),,\n" "\\1,wrong,seen in the source\n" form "${form}")
string(REGEX REPLACE "(P02-1,[12],[^\n]*),,\n" "\\1,right,seen in the source\n" form "${form}")
file(WRITE "${here}/two.csv" "${form}")
measure(0 "not checked .exit 2.     1\n.*windows with a wrong fault: 0 of 1, .*\nof these with nothing right in them: 0\n.*no focus sign      1      0      1     0         1\n" count "${TOOL}" half two.csv 2)
