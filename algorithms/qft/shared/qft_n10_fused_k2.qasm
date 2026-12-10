OPENQASM 2.0;
include "qelib1.inc";

gate fused_0 a0 {
  u2(0,pi) a0;
}

gate fused_1 a0 {
  u2(0,pi) a0;
}

gate fused_2 a0 {
  u2(0,pi) a0;
}

gate fused_3 a0 {
  u2(0,pi) a0;
}

gate fused_4 a0 {
  u2(0,pi) a0;
}

gate fused_5 a0 {
  u1(pi/4) a0;
}

gate fused_6 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_7 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_8 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_9 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
  u1(pi/32) a1;
}

gate fused_10 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_11 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_12 a0,a1 {
  cx a1,a0;
  u1(-pi/32) a0;
  cx a1,a0;
  u1(pi/32) a0;
  u1(pi/64) a1;
}

gate fused_13 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
  u1(pi/32) a1;
}

gate fused_14 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_15 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_16 a0,a1 {
  cx a1,a0;
  u1(-pi/64) a0;
  cx a1,a0;
  u1(pi/64) a0;
  u1(pi/128) a1;
}

gate fused_17 a0,a1 {
  cx a1,a0;
  u1(-pi/32) a0;
  cx a1,a0;
  u1(pi/32) a0;
  u1(pi/64) a1;
}

gate fused_18 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
  u1(pi/32) a1;
}

gate fused_19 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_20 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_21 a0,a1 {
  cx a1,a0;
  u1(-pi/128) a0;
  cx a1,a0;
  u1(pi/128) a0;
  u1(pi/256) a1;
}

gate fused_22 a0,a1 {
  cx a1,a0;
  u1(-pi/64) a0;
  cx a1,a0;
  u1(pi/64) a0;
  u1(pi/128) a1;
}

gate fused_23 a0,a1 {
  cx a1,a0;
  u1(-pi/32) a0;
  cx a1,a0;
  u1(pi/32) a0;
  u1(pi/64) a1;
}

gate fused_24 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
  u1(pi/32) a1;
}

gate fused_25 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_26 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_27 a0,a1 {
  cx a1,a0;
  u1(-pi/256) a0;
  cx a1,a0;
  u1(pi/256) a0;
  u1(pi/512) a1;
}

gate fused_28 a0,a1 {
  cx a1,a0;
  u1(-pi/128) a0;
  cx a1,a0;
  u1(pi/128) a0;
  u1(pi/256) a1;
}

gate fused_29 a0,a1 {
  cx a1,a0;
  u1(-pi/64) a0;
  cx a1,a0;
  u1(pi/64) a0;
  u1(pi/128) a1;
}

gate fused_30 a0,a1 {
  cx a1,a0;
  u1(-pi/32) a0;
  cx a1,a0;
  u1(pi/32) a0;
  u1(pi/64) a1;
}

gate fused_31 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
  u1(pi/32) a1;
}

gate fused_32 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_33 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_34 a0,a1 {
  cx a1,a0;
  u1(-pi/512) a0;
  cx a1,a0;
  u1(pi/512) a0;
  u1(pi/1024) a1;
}

gate fused_35 a0,a1 {
  cx a1,a0;
  u1(-pi/256) a0;
  cx a1,a0;
  u1(pi/256) a0;
  u1(pi/512) a1;
}

gate fused_36 a0,a1 {
  cx a1,a0;
  u1(-pi/128) a0;
  cx a1,a0;
  u1(pi/128) a0;
  u1(pi/256) a1;
}

gate fused_37 a0,a1 {
  cx a1,a0;
  u1(-pi/64) a0;
  cx a1,a0;
  u1(pi/64) a0;
  u1(pi/128) a1;
}

gate fused_38 a0,a1 {
  cx a1,a0;
  u1(-pi/32) a0;
  cx a1,a0;
  u1(pi/32) a0;
  u1(pi/64) a1;
}

gate fused_39 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
  u1(pi/32) a1;
}

gate fused_40 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
  u1(pi/16) a1;
}

gate fused_41 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(pi/4,-3*pi/4) a0;
  u1(pi/8) a1;
}

gate fused_42 a0,a1 {
  cx a1,a0;
  u1(-pi/1024) a0;
  cx a1,a0;
  u1(pi/1024) a0;
}

gate fused_43 a0,a1 {
  cx a1,a0;
  u1(-pi/512) a0;
  cx a1,a0;
  u1(pi/512) a0;
}

gate fused_44 a0,a1 {
  cx a1,a0;
  u1(-pi/256) a0;
  cx a1,a0;
  u1(pi/256) a0;
}

gate fused_45 a0,a1 {
  cx a1,a0;
  u1(-pi/128) a0;
  cx a1,a0;
  u1(pi/128) a0;
}

gate fused_46 a0,a1 {
  cx a1,a0;
  u1(-pi/64) a0;
  cx a1,a0;
  u1(pi/64) a0;
}

gate fused_47 a0,a1 {
  cx a1,a0;
  u1(-pi/32) a0;
  cx a1,a0;
  u1(pi/32) a0;
}

gate fused_48 a0,a1 {
  cx a1,a0;
  u1(-pi/16) a0;
  cx a1,a0;
  u1(pi/16) a0;
}

gate fused_49 a0,a1 {
  cx a1,a0;
  u1(-pi/8) a0;
  cx a1,a0;
  u1(pi/8) a0;
}

gate fused_50 a0,a1 {
  cx a1,a0;
  u1(-pi/4) a0;
  cx a1,a0;
  u2(0,-3*pi/4) a0;
}

gate fused_51 a0,a1 {
  cx a0,a1;
  cx a1,a0;
  cx a0,a1;
}

gate fused_52 a0,a1 {
  cx a0,a1;
  cx a1,a0;
  cx a0,a1;
}

gate fused_53 a0,a1 {
  cx a0,a1;
  cx a1,a0;
  cx a0,a1;
}

gate fused_54 a0,a1 {
  cx a0,a1;
  cx a1,a0;
  cx a0,a1;
}

gate fused_55 a0,a1 {
  cx a0,a1;
  cx a1,a0;
  cx a0,a1;
}

qreg q[10];
fused_0 q[0];
fused_1 q[2];
fused_2 q[4];
fused_3 q[7];
fused_4 q[8];
fused_5 q[9];
fused_6 q[8],q[9];
fused_7 q[7],q[9];
fused_8 q[7],q[8];
fused_9 q[6],q[9];
fused_10 q[6],q[8];
fused_11 q[6],q[7];
fused_12 q[5],q[9];
fused_13 q[5],q[8];
fused_14 q[5],q[7];
fused_15 q[5],q[6];
fused_16 q[4],q[9];
fused_17 q[4],q[8];
fused_18 q[4],q[7];
fused_19 q[4],q[6];
fused_20 q[4],q[5];
fused_21 q[3],q[9];
fused_22 q[3],q[8];
fused_23 q[3],q[7];
fused_24 q[3],q[6];
fused_25 q[3],q[5];
fused_26 q[3],q[4];
fused_27 q[2],q[9];
fused_28 q[2],q[8];
fused_29 q[2],q[7];
fused_30 q[2],q[6];
fused_31 q[2],q[5];
fused_32 q[2],q[4];
fused_33 q[2],q[3];
fused_34 q[1],q[9];
fused_35 q[1],q[8];
fused_36 q[1],q[7];
fused_37 q[1],q[6];
fused_38 q[1],q[5];
fused_39 q[1],q[4];
fused_40 q[1],q[3];
fused_41 q[1],q[2];
fused_42 q[0],q[9];
fused_43 q[0],q[8];
fused_44 q[0],q[7];
fused_45 q[0],q[6];
fused_46 q[0],q[5];
fused_47 q[0],q[4];
fused_48 q[0],q[3];
fused_49 q[0],q[2];
fused_50 q[0],q[1];
fused_51 q[0],q[9];
fused_52 q[1],q[8];
fused_53 q[2],q[7];
fused_54 q[3],q[6];
fused_55 q[4],q[5];
