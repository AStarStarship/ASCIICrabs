# Chinese Room Objects

|      Class | Code | Description       |
|-----------:|:----:|:------------------|
|      Array | ARY  | An *ASCII Array*. |
|        Bin | BIN  | A *B-Input Sequence*, or *B-Input*, is an A*B B-Input Stream. |
|       Bout | BOU  | A *B-Output Sequence*, or *B-Output*, is an A*B B-Output Stream. |
|      Clock | CLK  | Used for 32-bit and 64-bit timestamps. |
|       Door | DOR  | A door in a Chinese Room that leads to another Chinese Room or Agent. |
|      Floor | FLR  | Wall 0 of a Chinese Room: an inline ASCII Dictionary (List of values plus a key Table at index 0) carved from the Room's own socket. There is no separate wall-0 allocation. |
|  Interrupt | INT  | An Interrupt that causes the Room to Reset.  |
| Expression | EXP  | An asynchronous Group structured expression. |
|        Log | LOG  | A EXP used for a log. |
|     Portal | PTL  | A B-Sequence portal to another Chinese Room. |
|       Room | ROO  | A Chinese Room that can read and write B-Sequences. |
|        Set | SET  | Interface for a *ASCII Set Data Type*. |
|       Slot | SLT  | A slot (i.e. Socket) in a Door in a Chinese Room in the form of a Ring Buffer Socket. |
|      Table | TBL  | A Symbol Table implemented as a Set with no data. |
|       Wall | WAL  | A Wall in a Chinese Room composed of a contiguous word-aligned block of memory. |
