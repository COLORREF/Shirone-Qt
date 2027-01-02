if (NOT VARIANT MATCHES "^(singlethread|multithread)$")
    message(FATAL_ERROR "Invalid WASM variant: ${VARIANT}")
endif ()
set(stem "Shirone-Qt-${VARIANT}")
file(MAKE_DIRECTORY "${DEPLOY_DIR}")
foreach (name IN ITEMS "${stem}.js" "${stem}.wasm" qtloader.js)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${INPUT_DIR}/${name}" "${DEPLOY_DIR}/${name}" RESULT_VARIABLE result)
    if (NOT result EQUAL 0)
        message(FATAL_ERROR "Failed to deploy ${name}; active build metadata was not updated")
    endif ()
endforeach ()
file(SHA256 "${DEPLOY_DIR}/${stem}.js" js_hash)
file(SHA256 "${DEPLOY_DIR}/${stem}.wasm" wasm_hash)
file(SIZE "${DEPLOY_DIR}/${stem}.wasm" wasm_bytes)
# 最后更新入口元数据：标识实际复制成功的文件，并为浏览器提供缓存版本。
file(WRITE "${DEPLOY_DIR}/wasm-build.${VARIANT}.json.tmp"
        "{\n  \"variant\": \"${VARIANT}\",\n  \"stem\": \"${stem}\",\n  \"js_sha256\": \"${js_hash}\",\n  \"wasm_sha256\": \"${wasm_hash}\",\n  \"wasm_bytes\": ${wasm_bytes}\n}\n")
file(RENAME "${DEPLOY_DIR}/wasm-build.${VARIANT}.json.tmp" "${DEPLOY_DIR}/wasm-build.json")
# 清理旧命名的发布文件，避免与带线程后缀的产物混淆。
file(REMOVE "${DEPLOY_DIR}/Shirone-Qt.js" "${DEPLOY_DIR}/Shirone-Qt.wasm")
