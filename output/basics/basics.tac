# citu tac v1
# source: examples/basics.citu
# level: 1
func main
  a_2 = 17
  b_3 = 5
  rate_4 = 2.5
  total_5 = 0
  param a_2
  param b_3
  printf "a = %d, b = %d\n" 2
  t1 = add.i a_2 b_3
  param t1
  printf "a + b = %d\n" 1
  t2 = sub.i a_2 b_3
  param t2
  printf "a - b = %d\n" 1
  t3 = mul.i a_2 b_3
  param t3
  printf "a * b = %d\n" 1
  t4 = div.i a_2 b_3
  param t4
  printf "a / b = %d\n" 1
  t5 = mod.i a_2 b_3
  param t5
  printf "a %% b = %d\n" 1
  t6 = mul.i a_2 b_3
  t7 = add.i t6 3
  total_5 = t7
  param total_5
  printf "total = %d\n" 1
  t8 = itof a_2
  t9 = mul.f t8 rate_4
  price_6 = t9
  param price_6
  printf "price = %f\n" 1
  t10 = itof 4
  t11 = div.f price_6 t10
  param t11
  printf "price / 4 = %.2f\n" 1
  t12 = ftoi price_6
  whole_7 = t12
  param whole_7
  printf "price stored in an int = %d\n" 1
  t13 = neg.i a_2
  t14 = mul.i b_3 2
  t15 = add.i t13 t14
  neg_8 = t15
  param neg_8
  printf "neg = %d\n" 1
  t16 = gt.i a_2 b_3
  param t16
  printf "a > b gives %d\n" 1
  t17 = eq.i a_2 b_3
  param t17
  printf "a == b gives %d\n" 1
  t19 = gt.i a_2 b_3
  iffalse t19 L2
  t20 = gt.i b_3 0
  iffalse t20 L2
  t18 = 1
  goto L1
L2:
  t18 = 0
L1:
  param t18
  printf "both true: %d\n" 1
  t22 = lt.i a_2 b_3
  iftrue t22 L4
  t23 = gt.i b_3 10
  iftrue t23 L4
  t21 = 0
  goto L3
L4:
  t21 = 1
L3:
  param t21
  printf "either true: %d\n" 1
  t24 = eq.i a_2 b_3
  t25 = not t24
  param t25
  printf "not: %d\n" 1
  t26 = add.i total_5 7
  total_5 = t26
  t27 = sub.i total_5 2
  total_5 = t27
  t28 = mul.i total_5 2
  total_5 = t28
  param total_5
  printf "total after updates = %d\n" 1
  t29 = add.i total_5 1
  total_5 = t29
  t30 = sub.i total_5 1
  total_5 = t30
  param total_5
  printf "total = %d\n" 1
  x_9 = 1
  x_10 = 100
  param x_10
  printf "inner x = %d\n" 1
  param x_9
  printf "outer x = %d\n" 1
  t31 = mul.i 60 60
  t32 = mul.i t31 24
  seconds_11 = t32
  param seconds_11
  printf "seconds in a day = %d\n" 1
  return 0
  return 0
endfunc
