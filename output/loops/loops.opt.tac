# citu tac v1
# source: examples/loops.citu
# level: 2
func main
  i_2 = 1
  sum_3 = 0
L1:
  t1 = le.i i_2 10
  iffalse t1 L2
  sum_3 = add.i sum_3 i_2
  i_2 = add.i i_2 1
  goto L1
L2:
  param sum_3
  printf "sum of 1 to 10 = %d\n" 1
  printf "even or odd:\n" 0
  n_4 = 1
L3:
  t2 = le.i n_4 6
  iffalse t2 L5
  t3 = mod.i n_4 2
  t4 = eq.i t3 0
  iffalse t4 L6
  param n_4
  printf "%d is even\n" 1
  goto L7
L6:
  param n_4
  printf "%d is odd\n" 1
L7:
L4:
  n_4 = add.i n_4 1
  goto L3
L5:
  marks_5 = 72
  t5 = ge.i marks_5 85
  iffalse t5 L8
  printf "grade A\n" 0
  goto L9
L8:
  t6 = ge.i marks_5 70
  iffalse t6 L10
  printf "grade B\n" 0
  goto L11
L10:
  t7 = ge.i marks_5 50
  iffalse t7 L12
  printf "grade C\n" 0
  goto L13
L12:
  printf "fail\n" 0
L13:
L11:
L9:
  printf "primes up to 30:\n" 0
  p_6 = 2
L14:
  t8 = le.i p_6 30
  iffalse t8 L16
  isprime_7 = 1
  d_8 = 2
L17:
  t9 = mul.i d_8 d_8
  t10 = le.i t9 p_6
  iffalse t10 L19
  t11 = mod.i p_6 d_8
  t12 = eq.i t11 0
  iffalse t12 L20
  isprime_7 = 0
  goto L19
L20:
L18:
  d_8 = add.i d_8 1
  goto L17
L19:
  iffalse isprime_7 L21
  param p_6
  printf "%d\n" 1
L21:
L15:
  p_6 = add.i p_6 1
  goto L14
L16:
  printf "odd numbers up to 10 using continue:\n" 0
  k_9 = 0
L22:
  t13 = lt.i k_9 10
  iffalse t13 L23
  k_9 = add.i k_9 1
  t14 = mod.i k_9 2
  t15 = eq.i t14 0
  iffalse t15 L24
  goto L22
L24:
  param k_9
  printf "%d " 1
  goto L22
L23:
  printf "\n" 0
  return 0
endfunc
