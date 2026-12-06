package main

import (
	"archive/zip"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func writeStubFiles(t *testing.T, dir string, names ...string) {
	t.Helper()
	if err := os.MkdirAll(dir, 0o755); err != nil {
		t.Fatal(err)
	}
	for _, name := range names {
		if err := os.WriteFile(filepath.Join(dir, name), []byte("stub"), 0o644); err != nil {
			t.Fatal(err)
		}
	}
}

func TestFindGame(t *testing.T) {
	t.Run("empty directory", func(t *testing.T) {
		root := t.TempDir()
		if got := findGame(root); got != "" {
			t.Fatalf("findGame(%q) = %q, want empty", root, got)
		}
	})

	t.Run("incomplete runtime falls back to complete playtest", func(t *testing.T) {
		root := t.TempDir()
		writeStubFiles(t, filepath.Join(root, "runtime"), gameExe, gamePack) // missing simDLL
		want := filepath.Join(root, "build", "playtest")
		writeStubFiles(t, want, gameExe, gamePack, simDLL)
		if got := findGame(root); got != want {
			t.Fatalf("findGame(%q) = %q, want %q", root, got, want)
		}
	})

	t.Run("runtime preferred over playtest when complete", func(t *testing.T) {
		root := t.TempDir()
		want := filepath.Join(root, "runtime")
		writeStubFiles(t, want, gameExe, gamePack, simDLL)
		writeStubFiles(t, filepath.Join(root, "build", "playtest"), gameExe, gamePack, simDLL)
		if got := findGame(root); got != want {
			t.Fatalf("findGame(%q) = %q, want %q", root, got, want)
		}
	})
}

func writeZip(t *testing.T, path string, files map[string]string) {
	t.Helper()
	f, err := os.Create(path)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	zw := zip.NewWriter(f)
	for name, body := range files {
		w, err := zw.Create(name)
		if err != nil {
			t.Fatal(err)
		}
		if _, err := w.Write([]byte(body)); err != nil {
			t.Fatal(err)
		}
	}
	if err := zw.Close(); err != nil {
		t.Fatal(err)
	}
}

func TestUnzip(t *testing.T) {
	t.Run("extracts nested files", func(t *testing.T) {
		tmp := t.TempDir()
		archive := filepath.Join(tmp, "good.zip")
		writeZip(t, archive, map[string]string{
			"top.txt":        "hello",
			"nested/sub.txt": "world",
		})
		dst := filepath.Join(tmp, "out")
		if err := unzip(archive, dst); err != nil {
			t.Fatalf("unzip failed: %v", err)
		}
		for rel, want := range map[string]string{"top.txt": "hello", filepath.Join("nested", "sub.txt"): "world"} {
			got, err := os.ReadFile(filepath.Join(dst, rel))
			if err != nil {
				t.Fatalf("reading %s: %v", rel, err)
			}
			if string(got) != want {
				t.Fatalf("%s = %q, want %q", rel, string(got), want)
			}
		}
	})

	t.Run("rejects path traversal", func(t *testing.T) {
		tmp := t.TempDir()
		archive := filepath.Join(tmp, "bad.zip")
		writeZip(t, archive, map[string]string{
			"../escape.txt": "nope",
		})
		dst := filepath.Join(tmp, "out")
		err := unzip(archive, dst)
		if err == nil || !strings.Contains(err.Error(), "unsafe path in zip") {
			t.Fatalf("unzip error = %v, want unsafe path in zip", err)
		}
		if _, statErr := os.Stat(filepath.Join(tmp, "escape.txt")); !os.IsNotExist(statErr) {
			t.Fatalf("escaped file should not exist, stat err = %v", statErr)
		}
	})
}
