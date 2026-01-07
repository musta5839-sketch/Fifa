#!/usr/bin/env python3
import os
import sys
import subprocess
import requests
import textwrap
import time
import re

# ===================== CONFIGURATION =====================
APP_NAME = "NativeAI_App"
PKG = "com.native.generated"
PKG_PATH = PKG.replace(".", "/")

# API Configuration
DEEPSEEK_API_KEY = os.getenv("DEEPSEEK_API_KEY")
GITHUB_REPO_URL = os.getenv("GITHUB_REPO_URL")
API_URL = "https://api.deepseek.com/chat/completions"
MODEL = "deepseek-coder"

if not DEEPSEEK_API_KEY or not GITHUB_REPO_URL:
    print("❌ Error: Please set DEEPSEEK_API_KEY and GITHUB_REPO_URL environment variables.")
    sys.exit(1)

# ===================== UTILITIES =====================
def write_file(path, content):
    """Writes content to a file, creating directories if needed."""
    full_path = os.path.join(os.getcwd(), path)
    os.makedirs(os.path.dirname(full_path), exist_ok=True)
    with open(full_path, "w", encoding="utf-8") as f:
        f.write(textwrap.dedent(content).strip())
    print(f"📄 Created: {path}")

def clean_ai_output(text):
    """Removes Markdown code fences from AI response."""
    text = re.sub(r"```[a-zA-Z]*\n", "", text)
    text = re.sub(r"\n```", "", text)
    return text.strip()

def ask_ai(messages, temperature=0.0):
    """Sends a request to DeepSeek API."""
    headers = {
        "Authorization": f"Bearer {DEEPSEEK_API_KEY}",
        "Content-Type": "application/json"
    }
    data = {
        "model": MODEL,
        "messages": messages,
        "temperature": temperature,
        "max_tokens": 8000
    }
    
    try:
        response = requests.post(API_URL, headers=headers, json=data, timeout=120)
        response.raise_for_status()
        return response.json()["choices"][0]["message"]["content"]
    except Exception as e:
        print(f"⚠️ AI Request Failed: {e}")
        sys.exit(1)

def generate_module(description, context, module_name, requirements):
    """Generates code in a loop until the AI marks it as complete."""
    print(f"⏳ Generating Module: {module_name}...")
    
    system_prompt = f"""
You are a Senior Android NDK Developer.
App Description: {description}
Current Task: Implement {module_name}
Context: {context}

RULES:
1. Output ONLY valid code.
2. Use Standard C++17.
3. Ensure strict compatibility with 'engine_types.h'.
4. Do NOT use placeholders (like // TODO). Implement real logic.
5. If the code is too long, stop at a logical point.
6. ONLY when the file is 100% complete and valid, append exactly: MODULE_COMPLETE
"""
    
    history = [{"role": "system", "content": system_prompt}, 
               {"role": "user", "content": f"Write the code for {module_name}. Follow the requirements:\n{requirements}"}]
    
    full_code = ""
    while True:
        chunk = ask_ai(history, temperature=0.05)
        is_complete = "MODULE_COMPLETE" in chunk
        clean_chunk = chunk.replace("MODULE_COMPLETE", "")
        full_code += clean_chunk
        
        if is_complete:
            break
            
        print(f"   ...continuing generation for {module_name}")
        history.append({"role": "assistant", "content": chunk})
        history.append({"role": "user", "content": "Continue exactly where you left off."})
        time.sleep(1)

    return clean_ai_output(full_code)

# ===================== MAIN FLOW =====================

def main():
    print("==========================================")
    print("      AI NATIVE APP GENERATOR (vSafe)     ")
    print("==========================================")
    
    app_desc = input("📝 Describe your App/Game in detail:\n> ").strip()
    if not app_desc:
        print("❌ Description required.")
        sys.exit(1)

    # 0. GITIGNORE (CRITICAL FIX)
    print("\n🛡️ Phase 0: Securing Git Environment...")
    gitignore_content = """
    .gradle/
    build/
    app/build/
    local.properties
    .idea/
    *.iml
    *.log
    .DS_Store
    android-sdk/
    .sdkman/
    captures/
    .externalNativeBuild/
    .cxx/
    """
    write_file(".gitignore", gitignore_content)

    # 1. ARCHITECTURE PHASE
    print("\n🏗️ Phase 1: Designing Architecture...")
    shared_header_prompt = """
Define a shared C++ header file named 'engine_types.h'.
It must contain:
1. Structs for GameState.
2. Function declarations for:
   - bool InitEngine();
   - void UpdateLogic(float deltaTime);
   - void RenderFrame();
   - void ShutdownEngine();
   - void ProcessInput(int x, int y, int action);
3. Any necessary includes (GLES3, etc).
"""
    shared_header_code = generate_module(app_desc, "Core Architecture", "engine_types.h", shared_header_prompt)
    write_file("app/src/main/cpp/engine_types.h", shared_header_code)

    # 2. MANIFEST PHASE
    print("\n🛡️ Phase 2: Configuring Manifest...")
    manifest_prompt = f"""
Generate the full AndroidManifest.xml.
Package: {PKG}
- Analyze the user description "{app_desc}" to determine required permissions.
- Include the MainActivity declaration.
- Ensure 'android:hasCode="true"'.
"""
    manifest_code = generate_module(app_desc, "Manifest", "AndroidManifest.xml", manifest_prompt)
    write_file("app/src/main/AndroidManifest.xml", manifest_code)

    # 3. IMPLEMENTATION PHASE
    print("\n💻 Phase 3: Implementing Native Modules...")
    
    modules = {
        "logic.cpp": "Implements UpdateLogic and ProcessInput. Contains the core game rules/app logic.",
        "renderer.cpp": "Implements InitEngine, RenderFrame, ShutdownEngine. Handles OpenGL ES setup and drawing.",
        "entry_point.cpp": "JNI Bridge. Must implement Java_com_native_generated_MainActivity_nativeLoop and call the engine functions."
    }

    shared_context = f"You MUST include 'engine_types.h'. The header content is:\n{shared_header_code}"

    for filename, role in modules.items():
        code = generate_module(app_desc, shared_context, filename, role)
        write_file(f"app/src/main/cpp/{filename}", code)

    # 4. JAVA PHASE
    print("\n☕ Phase 4: Writing Java Layer...")
    java_code = f"""
package {PKG};
import android.app.Activity;
import android.os.Bundle;
import android.view.SurfaceHolder;
import android.view.SurfaceView;

public class MainActivity extends Activity implements SurfaceHolder.Callback {{
    static {{ System.loadLibrary("native-lib"); }}

    private SurfaceView surfaceView;

    @Override
    protected void onCreate(Bundle savedInstanceState) {{
        super.onCreate(savedInstanceState);
        surfaceView = new SurfaceView(this);
        surfaceView.getHolder().addCallback(this);
        setContentView(surfaceView);
    }}

    @Override
    public void surfaceCreated(SurfaceHolder holder) {{
        nativeInit();
        new Thread(() -> {{
            while (true) {{
                nativeRender();
            }}
        }}).start();
    }}

    @Override
    public void surfaceChanged(SurfaceHolder h, int f, int w, int height) {{ }}
    @Override
    public void surfaceDestroyed(SurfaceHolder h) {{ }}

    public native void nativeInit();
    public native void nativeRender();
}}
    """
    write_file(f"app/src/main/java/{PKG_PATH}/MainActivity.java", java_code)

    # 5. BUILD SYSTEM PHASE
    print("\n🔨 Phase 5: Generating Build Configuration...")
    
    cmake_content = """
    cmake_minimum_required(VERSION 3.22.1)
    project(NativeApp)
    add_library(native-lib SHARED entry_point.cpp logic.cpp renderer.cpp)
    find_library(log-lib log)
    find_library(gles-lib GLESv3)
    target_link_libraries(native-lib ${log-lib} ${gles-lib})
    """
    write_file("app/src/main/cpp/CMakeLists.txt", cmake_content)

    app_gradle = f"""
    plugins {{ id 'com.android.application' }}
    android {{
        namespace "{PKG}"
        compileSdk 34
        defaultConfig {{
            applicationId "{PKG}"
            minSdk 24
            targetSdk 34
            externalNativeBuild {{ cmake {{ cppFlags "-std=c++17" }} }}
        }}
        externalNativeBuild {{ cmake {{ path "src/main/cpp/CMakeLists.txt" }} }}
    }}
    """
    write_file("app/build.gradle", app_gradle)

    root_gradle = """
    plugins { id 'com.android.application' version '8.2.0' apply false }
    """
    write_file("build.gradle", root_gradle)
    write_file("settings.gradle", "include ':app'")

    github_action = """
    name: Build APK
    on: [push]
    jobs:
      build:
        runs-on: ubuntu-latest
        steps:
          - uses: actions/checkout@v4
          - uses: actions/setup-java@v4
            with:
              java-version: '17'
              distribution: 'temurin'
          - uses: android-actions/setup-android@v3
          - run: gradle :app:assembleDebug --no-daemon
          - uses: actions/upload-artifact@v4
            with:
              name: app-debug
              path: app/build/outputs/apk/debug/app-debug.apk
    """
    write_file(".github/workflows/build.yml", github_action)

    # 6. GIT PUSH PHASE
    print("\n🚀 Phase 6: Pushing to GitHub...")
    try:
        # Reset git in case it's messed up
        if os.path.exists(".git"):
            subprocess.run(["rm", "-rf", ".git"], shell=True)
            
        subprocess.run(["git", "init"], check=True)
        # Force add .gitignore first
        subprocess.run(["git", "add", ".gitignore"], check=True)
        # Add everything else (files in .gitignore will now be skipped)
        subprocess.run(["git", "add", "."], check=True)
        
        subprocess.run(["git", "config", "user.email", "ai@generator.bot"], check=False)
        subprocess.run(["git", "config", "user.name", "AI Generator"], check=False)
        
        subprocess.run(["git", "commit", "-m", "Initial AI Generation"], check=True)
        subprocess.run(["git", "branch", "-M", "main"], check=True)
        subprocess.run(["git", "remote", "add", "origin", GITHUB_REPO_URL], check=True)
        subprocess.run(["git", "push", "-u", "origin", "main", "--force"], check=True)
        
        print("\n✅ SUCCESS!")
        print(f"🔗 Track your build here: {GITHUB_REPO_URL}/actions")
        
    except subprocess.CalledProcessError as e:
        print(f"\n❌ Git Error: {e}")

if __name__ == "__main__":
    main()
