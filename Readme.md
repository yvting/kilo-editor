# Kilo (Terminal Text Editor)

## Description

This is an implementation of the kilo editor originally developed by
[antirez](https://antirez.com/news/108). I followed the excellent tutorial 
written by [Paige Ruten](https://viewsourcecode.org/snaptoken/kilo/) pretty
much step-by-step. The differences are that:

* I tried to make the code more "modular" by splitting it into
  multiple files classified by their functionalities. This makes it a
  bit easier for me to manage the complexity of the code base.
  
* Originally, the editor configuration is a global variable. I instead
  maintain an editor configuration struct on the stack and pass its
  reference to every function that manipulates editor states. This
  should make the code more reusable and also make it easier to
  support editing multiple files in the future.

* I added the support to compile on windows by exploiting the [console
  virtual terminal sequences on windows](https://learn.microsoft.com/en-us/windows/console/console-virtual-terminal-sequences).
  
* I made various minor improvements (e.g., better positioning for the
  cursor during search, highlighting hexadecimal numbers,
  automatically inserting a right amount of tabs when a new line is
  added by pressing the enter key, etc.).
  
## Compiling and Running the Editor

To compile the source code on Linux/Cygwin, clone this repository and
run `make`. An executable file named `kilo` should be generated.

To compile on windows, you must first install the MSVC toolchain (I
use Visual Studio Community 2026 which is freely available online). Then,
open `Developer Command Prompt for VS`, navigate to the local
directory of this repo, run `compile`. An executable named `win_kilo`
should be generated.

Run the executable with no argument or a single argument for the name
of the file to be edited. Screenshots of running it on Cygwin and
Windows are displayed as follows.

![Screenshot on Cygwin](pics/cygwin-screenshot.png 'Screenshot on Cygwin')

![Screenshot on Windows](pics/win-cmd-screenshot.png 'Screenshot on Windows')
