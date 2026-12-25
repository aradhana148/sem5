#lang sicp
(define (filter pred l)
  (if (null? l)
      '()
      (let ((x (car l)))
        (if (pred x)
            (cons x (filter pred (cdr l)))
            (filter pred (cdr l))))))

(define (sort lst)
  (define (insert word l)
    (cond ((null? l) (list word))
          ((string<=? word (car l)) (cons word l))
          (else (cons (car l) (insert word (cdr l))))))
  (if (null? lst)
      '()
      (insert (car lst) (sort (cdr lst)))))

(define (words-longer-than lst k)
  (sort (filter (lambda (x) (> (string-length x) k)) lst)))

(words-longer-than '("the" "quick" "brown" "fox" "jumps") 3)
; -> ("brown" "jumps" "quick")

(words-longer-than '("a" "to" "cat" "dogs") 2)
; -> ("cat" "dogs")

(words-longer-than '() 5)
; -> ()

(words-longer-than '("elephant" "giraffe") 3)
; -> ("elephant" "giraffe")

(words-longer-than '("Aaa" "aaa" "B") 2)
; -> ("Aaa" "aaa")

(words-longer-than '("beta" "alpha" "lambda") 3)
; -> ("alpha" "beta" "lambda")