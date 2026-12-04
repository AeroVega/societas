// Societas launcher: the Societas.exe at the repository root.
//
// Double-click it and the game starts. It looks for a packaged game (the
// Godot runtime, Societas.pck and the simulation DLL) in ./runtime, then in
// ./build/playtest. If neither exists it downloads the latest release from
// GitHub into ./runtime, showing progress in a console window, and starts it.
// Built as a Windows GUI program so nothing flashes when the game is ready.
package main

import (
	"archive/zip"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"syscall"
	"time"
	"unsafe"
)

var releaseURL = "https://github.com/AeroVega/societas/releases/latest/download/Societas-windows.zip"

const (
	gameExe  = "Societas.exe"
	gamePack = "Societas.pck"
	simDLL   = "societas_sim.windows.template_debug.x86_64.dll"
)

var (
	user32       = syscall.NewLazyDLL("user32.dll")
	kernel32     = syscall.NewLazyDLL("kernel32.dll")
	messageBoxW  = user32.NewProc("MessageBoxW")
	allocConsole = kernel32.NewProc("AllocConsole")
)

func main() {
	self, err := os.Executable()
	if err != nil {
		fail("Societas could not find itself: " + err.Error())
	}
	root := filepath.Dir(self)

	if dir := findGame(root); dir != "" {
		start(dir)
		return
	}

	runtime := filepath.Join(root, "runtime")
	allocConsole.Call()
	fmt.Println("Societas: first run. Downloading the game (one time only)...")
	fmt.Println(releaseURL)
	fmt.Println()
	if err := install(runtime); err != nil {
		fail("Societas could not download the game.\n\n" + err.Error() +
			"\n\nCheck your internet connection and try again. If it keeps failing, " +
			"download Societas-windows.zip from\nhttps://github.com/AeroVega/societas/releases " +
			"and unzip it into a folder named \"runtime\" next to this file.")
	}
	if dir := findGame(root); dir != "" {
		start(dir)
		return
	}
	fail("The download finished but the game files are missing from " + runtime + ".")
}

// findGame returns the first folder under root holding a complete game.
func findGame(root string) string {
	for _, sub := range []string{"runtime", filepath.Join("build", "playtest")} {
		dir := filepath.Join(root, sub)
		ok := true
		for _, f := range []string{gameExe, gamePack, simDLL} {
			if _, err := os.Stat(filepath.Join(dir, f)); err != nil {
				ok = false
				break
			}
		}
		if ok {
			return dir
		}
	}
	return ""
}

func start(dir string) {
	cmd := exec.Command(filepath.Join(dir, gameExe), os.Args[1:]...)
	cmd.Dir = dir
	if err := cmd.Start(); err != nil {
		fail("Societas could not start: " + err.Error())
	}
}

// install downloads the release zip and unpacks it into dir. It extracts to a
// temporary folder first, so an interrupted download never leaves a half game.
func install(dir string) error {
	client := &http.Client{Timeout: 30 * time.Minute}
	resp, err := client.Get(releaseURL)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return fmt.Errorf("the server answered \"%s\"", resp.Status)
	}

	tmp, err := os.CreateTemp("", "societas-*.zip")
	if err != nil {
		return err
	}
	defer os.Remove(tmp.Name())
	var done int64
	buf := make([]byte, 256*1024)
	last := time.Now()
	for {
		n, rerr := resp.Body.Read(buf)
		if n > 0 {
			if _, werr := tmp.Write(buf[:n]); werr != nil {
				tmp.Close()
				return werr
			}
			done += int64(n)
			if time.Since(last) > 250*time.Millisecond {
				last = time.Now()
				progress(done, resp.ContentLength)
			}
		}
		if rerr == io.EOF {
			break
		}
		if rerr != nil {
			tmp.Close()
			return rerr
		}
	}
	tmp.Close()
	progress(done, resp.ContentLength)
	fmt.Println("\nUnpacking...")

	staging := dir + ".partial"
	os.RemoveAll(staging)
	if err := unzip(tmp.Name(), staging); err != nil {
		os.RemoveAll(staging)
		return err
	}
	os.RemoveAll(dir)
	return os.Rename(staging, dir)
}

func progress(done, total int64) {
	if total > 0 {
		fmt.Printf("\r  %3d%%  %d / %d MB", done*100/total, done>>20, total>>20)
	} else {
		fmt.Printf("\r  %d MB", done>>20)
	}
}

func unzip(src, dst string) error {
	r, err := zip.OpenReader(src)
	if err != nil {
		return err
	}
	defer r.Close()
	for _, f := range r.File {
		target := filepath.Join(dst, f.Name)
		if !strings.HasPrefix(target, filepath.Clean(dst)+string(os.PathSeparator)) {
			return fmt.Errorf("unsafe path in zip: %s", f.Name)
		}
		if f.FileInfo().IsDir() {
			os.MkdirAll(target, 0o755)
			continue
		}
		if err := os.MkdirAll(filepath.Dir(target), 0o755); err != nil {
			return err
		}
		in, err := f.Open()
		if err != nil {
			return err
		}
		out, err := os.Create(target)
		if err != nil {
			in.Close()
			return err
		}
		_, err = io.Copy(out, in)
		in.Close()
		out.Close()
		if err != nil {
			return err
		}
	}
	return nil
}

func fail(msg string) {
	title, _ := syscall.UTF16PtrFromString("Societas")
	text, _ := syscall.UTF16PtrFromString(msg)
	messageBoxW.Call(0, uintptr(unsafe.Pointer(text)), uintptr(unsafe.Pointer(title)), 0x10)
	os.Exit(1)
}
