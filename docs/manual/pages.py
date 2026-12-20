"""The manual's pages, chapter by chapter (ch1 .. ch5). Every figure is the plugin's own screen (trace.py) or the sound
of a drum (drums.py)."""
import pathlib

import ch1
import ch2
import ch2b
import ch3
import ch4
import ch5
from parts import Book


def build(figs):
    marks, total = {}, 48
    for _ in range(2):   # once for the page numbers, once for the book
        book = Book(figs, marks, total)
        book.root = pathlib.Path(__file__).parents[2]
        for chapter in (ch1, ch2, ch2b, ch3, ch4, ch5):
            chapter.build(book)
        marks, total = book.found, len(book.out)
    return ''.join(book.out)
