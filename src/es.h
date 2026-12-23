#pragma once
#include <stdint.h>
void es_init(void);
void es_close(void);
int es_poll(int wait);
int es_rows(int mode);
const char *es_label(int row);
void es_value(int i,char *b,int m);
int es_action(int row);
int es_skin(int current,int d);
int es_scenes(void);
const char *es_name(int id);
uint32_t es_color(int k);
void es_art(float x,float y,float s,float alpha);
int es_param(int k);
int es_parent(void);
uint32_t es_tint(int k);
