/* -*-c-*- */



#define MGA_WARP_TGZ     0
#define MGA_WARP_TGZA    (MGA_ALPHA_BIT)
#define MGA_WARP_TGZAF   (MGA_FOG_BIT|MGA_ALPHA_BIT)
#define MGA_WARP_TGZF    (MGA_FOG_BIT)
#define MGA_WARP_TGZS    (MGA_SPEC_BIT)
#define MGA_WARP_TGZSA   (MGA_SPEC_BIT|MGA_ALPHA_BIT)
#define MGA_WARP_TGZSAF  (MGA_SPEC_BIT|MGA_ALPHA_BIT|MGA_FOG_BIT)
#define MGA_WARP_TGZSF   (MGA_SPEC_BIT|MGA_FOG_BIT)

#define MGA_WARP_T2GZ    (MGA_TEX1_BIT)
#define MGA_WARP_T2GZA   (MGA_TEX1_BIT|MGA_ALPHA_BIT)
#define MGA_WARP_T2GZAF  (MGA_TEX1_BIT|MGA_ALPHA_BIT|MGA_FOG_BIT)
#define MGA_WARP_T2GZF   (MGA_TEX1_BIT|MGA_FOG_BIT)
#define MGA_WARP_T2GZS   (MGA_TEX1_BIT|MGA_SPEC_BIT)
#define MGA_WARP_T2GZSA  (MGA_TEX1_BIT|MGA_SPEC_BIT|MGA_ALPHA_BIT)
#define MGA_WARP_T2GZSAF (MGA_TEX1_BIT|MGA_SPEC_BIT|MGA_ALPHA_BIT|MGA_FOG_BIT)
#define MGA_WARP_T2GZSF  (MGA_TEX1_BIT|MGA_SPEC_BIT|MGA_FOG_BIT)

int mgaWarpWMISC = WM_wucodecache_enable | WM_wmaster_enable;


{
     WAITFIFO(3);
     if (MGA_IS_G200(MGAchipset)) {
	OUTREG(MGAREG_WIADDR, WIA_wmode_suspend);
	OUTREG(MGAREG_WGETMSB, 0x1606);
	OUTREG(MGAREG_WVRTXSZ, 7); /* may be set on something else later on*/
     } else {
	OUTREG(MGAREG_WIADDR2, WIA_wmode_suspend);
	OUTREG(MGAREG_WGETMSB, 0x00000E00);
	OUTREG(MGAREG_WVRTXSZ, 0x00001807);
	OUTREG(MGAREG_WACCEPTSEQ, 0x18000000);
     }
    
     /*
       wmisc can only be written once.  Be sure you write the correct thing
       to it !  You'll need a reboot to be able to reset it according to the
       docs.  I don't have the impression however that a reboot is required.
     */
     WAITFIFO(1);
     OUTREG(MGAREG_WMISC, mgaWarpWMISC | WM_wcacheflush_enable);
     wmisc = INREG(MGAREG_WMISC);
     if(wmisc != mgaWarpWMISC) {
	FatalError("[mga] WARP engine wrongly configured (%d != %d)."
	       "  Switch off your PC and try again.\n", wmisc, mgaWarpWMISC);
     }
}




/*
  This function copies the WARP microcode to somewhere into the
  AGP aperture (or somewhere in system mem) for WMISC=3 mode (bus
  mastering, warp code mem acts like cache)
*/
static int warpInstallMicrocode( void )
{
  unsigned int microcode_size;
  if (MGA_IS_G200()) {
    void *pcbase, *vcbase;

    /* FIXME: if we ever want clean deallocation of memory, we'll have
       to keep track of this block in some persistent scope */

    PMemBlock block;
#define CODESIZE(which) ((sizeof(which)/256 + 1)*256)
    microcode_size = CODESIZE(WARP_G200_tgz) +
      CODESIZE(WARP_G200_tgza) + CODESIZE(WARP_G200_tgzaf) +
      CODESIZE(WARP_G200_tgzf) + CODESIZE(WARP_G200_tgzs) +
      CODESIZE(WARP_G200_tgzsa) + CODESIZE(WARP_G200_tgzsaf) +
      CODESIZE(WARP_G200_tgzsf);
#undef CODESIZE
    block=mmAllocMem(sysmemHeap, microcode_size, 8, 0);
    if(!block) {
      mgaMsg(1, "Failed to allocate %d bytes for warp microcode\n",
	     microcode_size);
      mmDumpMemInfo(sysmemHeap);
      return 0;
    }
    mgaMsg(1, "Allocated %d bytes for G200 warp microcode\n",
	   microcode_size);
    pcbase = (void *)(sysmemPhysical + mmOffset( block ));
    vcbase = (void *)(sysmemVirtual + mmOffset( block ));
    memset(vcbase, 0, microcode_size);
#define mgaWarpInstallCode(which,where) {\
      mgaWarpIndex[where].Physaddr  = pcbase; \
      mgaWarpIndex[where].size  = sizeof(WARP_G200_ ## which); \
      memcpy(vcbase, WARP_G200_ ## which, sizeof(WARP_G200_ ## which)); \
      pcbase += (sizeof(WARP_G200_ ## which) / 256 + 1) * 256; \
      vcbase += (sizeof(WARP_G200_ ## which) / 256 + 1) * 256; \
    }
      
    mgaWarpInstallCode(tgz,    MGA_WARP_TGZ);
    mgaWarpInstallCode(tgza,   MGA_WARP_TGZA);
    mgaWarpInstallCode(tgzaf,  MGA_WARP_TGZAF);
    mgaWarpInstallCode(tgzf,   MGA_WARP_TGZF);
    mgaWarpInstallCode(tgzs,   MGA_WARP_TGZS);
    mgaWarpInstallCode(tgzsa,  MGA_WARP_TGZSA);
    mgaWarpInstallCode(tgzsaf, MGA_WARP_TGZSAF);
    mgaWarpInstallCode(tgzsf,  MGA_WARP_TGZSF);

#undef mgaWarpInstallCode
  } else { /*G400*/
    void *pcbase, *vcbase;
    /* FIXME: if we ever want clean deallocation of memory, we'll have
       to keep track of this block in some persistent scope */
    PMemBlock block;
#define CODESIZE(which) ((sizeof(which)/256 + 1)*256)
    microcode_size = CODESIZE(WARP_G400_t2gz) + CODESIZE(WARP_G400_t2gza) +
      CODESIZE(WARP_G400_t2gzaf) + CODESIZE(WARP_G400_t2gzf) +
      CODESIZE(WARP_G400_t2gzs) + CODESIZE(WARP_G400_t2gzsa) +
      CODESIZE(WARP_G400_t2gzsaf) + CODESIZE(WARP_G400_t2gzsf) +
      CODESIZE(WARP_G400_tgz) + CODESIZE(WARP_G400_tgza) +
      CODESIZE(WARP_G400_tgzaf) + CODESIZE(WARP_G400_tgzf) +
      CODESIZE(WARP_G400_tgzs) + CODESIZE(WARP_G400_tgzsa) +
      CODESIZE(WARP_G400_tgzsaf) + CODESIZE(WARP_G400_tgzsf);
#undef CODESIZE
    block=mmAllocMem(sysmemHeap, microcode_size, 8, 0);
    if(!block) {
      mgaMsg(1, "Failed to allocate %d bytes for warp microcode\n",
	     microcode_size);
      return 0;
    }
    mgaMsg(1, "Allocated %d bytes for G400 warp microcode\n",
	   microcode_size);
    pcbase = (void *)(sysmemPhysical + mmOffset( block ));
    vcbase = (void *)(sysmemVirtual + mmOffset( block ));
#define mgaWarpInstallCode(which, where) {\
      mgaWarpIndex[where].Physaddr = pcbase; \
      mgaWarpIndex[where].size = sizeof(WARP_G400_ ## which); \
      memcpy(vcbase, WARP_G400_ ## which, sizeof(WARP_G400_ ## which)); \
      pcbase += (sizeof(WARP_G400_ ## which) / 256 + 1) * 256; \
      vcbase += (sizeof(WARP_G400_ ## which) / 256 + 1) * 256; \
    }
    mgaWarpInstallCode(t2gz,    MGA_WARP_T2GZ);
    mgaWarpInstallCode(t2gza,   MGA_WARP_T2GZA);
    mgaWarpInstallCode(t2gzaf,  MGA_WARP_T2GZAF);
    mgaWarpInstallCode(t2gzf,   MGA_WARP_T2GZF);
    mgaWarpInstallCode(t2gzs,   MGA_WARP_T2GZS);
    mgaWarpInstallCode(t2gzsa,  MGA_WARP_T2GZSA);
    mgaWarpInstallCode(t2gzsaf, MGA_WARP_T2GZSAF);
    mgaWarpInstallCode(t2gzsf,  MGA_WARP_T2GZSF);
    mgaWarpInstallCode(tgz,     MGA_WARP_TGZ);
    mgaWarpInstallCode(tgza,    MGA_WARP_TGZA);
    mgaWarpInstallCode(tgzaf,   MGA_WARP_TGZAF);
    mgaWarpInstallCode(tgzf,    MGA_WARP_TGZF);
    mgaWarpInstallCode(tgzs,    MGA_WARP_TGZS);
    mgaWarpInstallCode(tgzsa,   MGA_WARP_TGZSA);
    mgaWarpInstallCode(tgzsaf,  MGA_WARP_TGZSAF);
    mgaWarpInstallCode(tgzsf,   MGA_WARP_TGZSF);
#undef mgaWarpInstallCode
  }
  dumpWarpCodeOffsets();
  
  return 1;
}


/*
  For debuging purposes
*/
void dumpWarpCodeOffsets(void)
{
   mgaMsg(1, "tgz     %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZ].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZ].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZ].size);
   mgaMsg(1, "tgza    %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZA].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZA].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZA].size);
   mgaMsg(1, "tgzaf   %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZAF].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZAF].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZAF].size);
   mgaMsg(1, "tgzf    %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZF].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZF].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZF].size);
   mgaMsg(1, "tgzs    %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZS].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZS].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZS].size);
   mgaMsg(1, "tgzsa   %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZSA].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZSA].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZSA].size);
   mgaMsg(1, "tgzsaf  %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZSAF].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZSAF].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZSAF].size);
   mgaMsg(1, "tgzsf   %p, %p, %d\n", mgaWarpIndex[MGA_WARP_TGZSF].Physaddr,
	  mgaWarpIndex[MGA_WARP_TGZSF].Virtaddr,
	  mgaWarpIndex[MGA_WARP_TGZSF].size);
   if(MGA_IS_G400()) {
      mgaMsg(1, "t2gz     %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZ].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZ].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZ].size);
      mgaMsg(1, "t2gza    %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZA].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZA].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZA].size);
      mgaMsg(1, "t2gzaf   %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZAF].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZAF].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZAF].size);
      mgaMsg(1, "t2gzf    %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZF].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZF].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZF].size);
      mgaMsg(1, "t2gzs    %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZS].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZS].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZS].size);
      mgaMsg(1, "t2gzsa   %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZSA].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZSA].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZSA].size);
      mgaMsg(1, "t2gzsaf  %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZSAF].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZSAF].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZSAF].size);
      mgaMsg(1, "t2gzsf   %p, %p, %d\n", mgaWarpIndex[MGA_WARP_T2GZSF].Physaddr,
	     mgaWarpIndex[MGA_WARP_T2GZSF].Virtaddr,
	     mgaWarpIndex[MGA_WARP_T2GZSF].size);
   }
}

