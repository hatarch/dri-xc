.data
.align 4
.globl _x86_3fv_3f	
_x86_3fv_3f:
                movl 4(%esp), %eax       /* load 'v' off stack */
                movl (%eax), %ecx        /* load v[0] */
                movl 4(%eax), %edx        /* load v[1] */
                movl 8(%eax), %eax        /* load v[2] */
                movl %ecx, 0x0      /* store v[0] to current vertex */
                movl %edx, 0x4      /* store v[1] to current vertex */
                movl %eax, 0x8      /* store v[2] to current vertex */
                ret
.globl _x86_3fv_3f_end	
_x86_3fv_3f_end:	
.globl _x86_3fv_3f		
_x86_3f_3f:
                movl $0x12345678, %edx  /* load buffer pointer */
                movl 4(%esp), %eax        /* load v[0] */
                movl %eax, (%edx)      /* store v[0] to current vertex */
                movl 8(%esp), %eax        /* load v[1] */
                movl %eax, 4(%edx)      /* store v[1] to current vertex */
                movl 12(%esp), %eax        /* load v[2] */
                movl %eax, 8(%edx)      /* store v[2] to current vertex */
                ret
_x86_3f_3f_end:	
	
