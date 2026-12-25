#lang sicp
(define (filter pred l)
  (if (null? l)
      '()
      (let ((x (car l)))
        (if (pred x)
            (cons x (filter pred (cdr l)))
            (filter pred (cdr l))))))

(define (primes-under n)
  (define (prime? x)
    (define (pri x c)
      (if (= c x)
          #t
          (if (= 0 (remainder x c))
              #f
              (pri x (+ c 1)))))
    (pri x 2))
  (define (enum x)
    (define (enumi x c l)
      (if (= c 1)
          l
          (enumi x (- c 1) (cons c l))))
    (enumi x (- x 1) nil))
  (filter prime? (enum n)))

(primes-under 10)
(primes-under 2)
(primes-under 20)
(primes-under 3)
(primes-under 120)
(primes-under 200) 