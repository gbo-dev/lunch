package main

import (
	"encoding/json"
	"math"
	"os"
	"path/filepath"
	"syscall"
	"time"
)

// Each launch contributes one point. Its weight halves every two weeks.
type usage struct {
	Score float64 `json:"score"`
	Last  int64   `json:"last"`
}

func (u usage) weight(now int64) float64 {
	return u.Score * math.Exp2((float64(u.Last)-float64(max(now, u.Last)))/(14*86400))
}

func loadUsage(path string) (map[string]usage, error) {
	entries := make(map[string]usage)
	data, err := os.ReadFile(path)
	if os.IsNotExist(err) {
		return entries, nil
	}
	if err != nil {
		return nil, err
	}
	if err = json.Unmarshal(data, &entries); err != nil {
		return nil, err
	}
	if entries == nil {
		entries = make(map[string]usage)
	}
	return entries, nil
}

func usageScores() map[string]float64 {
	entries, _ := loadUsage(statePath("usage.json"))
	now := time.Now().Unix()
	scores := make(map[string]float64, len(entries))
	for id, u := range entries {
		scores[id] = u.weight(now)
	}
	return scores
}

func recordLaunch(id string) error {
	path := statePath("usage.json")
	if id == "" || path == "" {
		return nil
	}
	dir := filepath.Dir(path)
	if err := os.MkdirAll(dir, 0700); err != nil {
		return err
	}
	// Different Wayland sessions can share state. Lock the directory since
	// the data file is atomically replaced on each successful launch.
	lock, err := os.Open(dir)
	if err != nil {
		return err
	}
	defer lock.Close()
	if err = syscall.Flock(int(lock.Fd()), syscall.LOCK_EX); err != nil {
		return err
	}
	entries, err := loadUsage(path)
	if err != nil {
		return err
	}
	now := time.Now().Unix()
	entries[id] = usage{Score: entries[id].weight(now) + 1, Last: now}
	data, err := json.Marshal(entries)
	if err != nil {
		return err
	}
	return writeState(path, data)
}
