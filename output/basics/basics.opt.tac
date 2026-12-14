# citu tac v1
# source: examples/basics.citu
# level: 2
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
  total_5 = add.i t6 3
  param total_5
  printf "total = %d\n" 1
  t7 = itof a_2
  price_6 = mul.f t7 rate_4
  param price_6
  printf "price = %f\n" 1
  t8 = div.f price_6 4.0
  param t8
  printf "price / 4 = %.2f\n" 1
  whole_7 = ftoi price_6
  param whole_7
  printf "price stored in an int = %d\n" 1
  t9 = neg.i a_2
  t10 = mul.i b_3 2
  neg_8 = add.i t9 t10
  param neg_8
  printf "neg = %d\n" 1
  t11 = gt.i a_2 b_3
  param t11
  printf "a > b gives %d\n" 1
  t12 = eq.i a_2 b_3
  param t12
  printf "a == b gives %d\n" 1
  t14 = gt.i a_2 b_3
  iffalse t14 L2
  t15 = gt.i b_3 0
  iffalse t15 L2
  t13 = 1
  goto L1
L2:
  t13 = 0
L1:
  param t13
  printf "both true: %d\n" 1
  t17 = lt.i a_2 b_3
  iftrue t17 L4
  t18 = gt.i b_3 10
  iftrue t18 L4
  t16 = 0
  goto L3
L4:
  t16 = 1
L3:
  param t16
  printf "either true: %d\n" 1
  t19 = eq.i a_2 b_3
  t20 = not t19
  param t20
  printf "not: %d\n" 1
  total_5 = add.i total_5 7
  total_5 = sub.i total_5 2
  total_5 = mul.i total_5 2
  param total_5
  printf "total after updates = %d\n" 1
  total_5 = add.i total_5 1
  total_5 = sub.i total_5 1
  param total_5
  printf "total = %d\n" 1
  x_9 = 1
  x_10 = 100
  param x_10
  printf "inner x = %d\n" 1
  param x_9
  printf "outer x = %d\n" 1
  seconds_11 = 86400
  param seconds_11
  printf "seconds in a day = %d\n" 1
  return 0
endfunc
