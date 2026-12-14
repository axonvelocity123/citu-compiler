# citu tac v1
# source: examples/functions.citu
# level: 1
func add a_8 b_9
  t1 = add.i a_8 b_9
  return t1
  return 0
endfunc
func factorial n_10
  t1 = le.i n_10 1
  iffalse t1 L1
  return 1
L1:
  t2 = sub.i n_10 1
  param t2
  t3 = call factorial 1
  t4 = mul.i n_10 t3
  return t4
  return 0
endfunc
func gcd a_11 b_12
L2:
  t1 = ne.i b_12 0
  iffalse t1 L3
  t2 = mod.i a_11 b_12
  r_13 = t2
  a_11 = b_12
  b_12 = r_13
  goto L2
L3:
  return a_11
  return 0
endfunc
func fib n_14
  t1 = lt.i n_14 2
  iffalse t1 L4
  return n_14
L4:
  t2 = sub.i n_14 1
  param t2
  t3 = call fib 1
  t4 = sub.i n_14 2
  param t4
  t5 = call fib 1
  t6 = add.i t3 t5
  return t6
  return 0
endfunc
func average a_15 b_16 c_17
  t1 = add.i a_15 b_16
  t2 = add.i t1 c_17
  t3 = itof t2
  t4 = div.f t3 3.0
  return t4
  return 0.0
endfunc
func table n_18
  i_19 = 1
L5:
  t1 = le.i i_19 5
  iffalse t1 L7
  t2 = mul.i n_18 i_19
  param n_18
  param i_19
  param t2
  printf "%d x %d = %d\n" 3
L6:
  t3 = add.i i_19 1
  i_19 = t3
  goto L5
L7:
  return
endfunc
func main
  param 4
  param 9
  t1 = call add 2
  param t1
  printf "add(4, 9) = %d\n" 1
  param 5
  t2 = call factorial 1
  param t2
  printf "5! = %d\n" 1
  param 10
  t3 = call factorial 1
  param t3
  printf "10! = %d\n" 1
  param 48
  param 18
  t4 = call gcd 2
  param t4
  printf "gcd(48, 18) = %d\n" 1
  param 70
  param 82
  param 91
  t5 = call average 3
  param t5
  printf "average = %f\n" 1
  k_20 = 0
L8:
  t6 = lt.i k_20 10
  iffalse t6 L10
  param k_20
  t7 = call fib 1
  param k_20
  param t7
  printf "fib(%d) = %d\n" 2
L9:
  t8 = add.i k_20 1
  k_20 = t8
  goto L8
L10:
  param 7
  call table 1
  return 0
  return 0
endfunc
