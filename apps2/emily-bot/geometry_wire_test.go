package main

import (
	"encoding/json"
	"testing"
)

// TestWallJSONDecodesEveryAxis: each axis needs its own json tag. With one tag shared by
// X/Y/Z (and SX/SY/SZ) encoding/json drops every conflicting field, so walls decoded as zeros.
func TestWallJSONDecodesEveryAxis(t *testing.T) {
	var exp levelExportJSON
	raw := `{"walls":[{"x":1,"y":2,"z":3,"sx":4,"sy":5,"sz":6}]}`
	if err := json.Unmarshal([]byte(raw), &exp); err != nil {
		t.Fatal(err)
	}
	want := wallJSON{X: 1, Y: 2, Z: 3, SX: 4, SY: 5, SZ: 6}
	if len(exp.Walls) != 1 || exp.Walls[0] != want {
		t.Fatalf("walls = %+v, want [%+v]", exp.Walls, want)
	}
}

// TestI16LittleEndian: i16 must read a little-endian int16, including the high byte and negatives.
func TestI16LittleEndian(t *testing.T) {
	cases := []struct {
		b    [2]byte
		want int16
	}{{[2]byte{0x34, 0x12}, 0x1234}, {[2]byte{0xC8, 0x00}, 200}, {[2]byte{0xFF, 0xFF}, -1}, {[2]byte{0x00, 0x80}, -32768}}
	for _, c := range cases {
		if got := i16(c.b[:], 0); got != c.want {
			t.Errorf("i16(% x) = %d, want %d", c.b, got, c.want)
		}
	}
}
