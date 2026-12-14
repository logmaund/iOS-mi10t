#pragma once
int layout_begin(void);
int layout_ready(void);
int layout_finish(int code);
int layout_inputs(const unsigned char *header,unsigned cached,unsigned local);
