/* TonTo K10 port of the HF Receiver AM front end. The resident driver owns I2C. */
static bool hf_property(uint16_t property, uint16_t value)
{
    uint8_t command[]={0x12,0,property>>8,property,value>>8,value};
    return A->si_io(command,sizeof command,0,0,50);
}
static void SI4732_PowerDown(void)
{
    uint8_t command=0x11;
    A->si_io(&command,1,0,0,100);
}
static bool SI4732_Init(void)
{
    const uint8_t power[]={1,0x11,5},control[]={0x80,4},antenna[]={0x81,4};
    SI4732_PowerDown();
    if(A->si_io(power,3,0,0,800) && A->si_io(control,2,0,0,50) &&
       A->si_io(antenna,2,0,0,50) && hf_property(0x0201,A->si_refclk()) &&
       hf_property(0x3302,0) && hf_property(0x3103,0x7800) && hf_property(0x4000,63))
        return true;
    SI4732_PowerDown();
    return false;
}
static bool SI4732_SetFrequency(uint16_t khz)
{
    uint8_t command[]={0x40,0,khz>>8,khz,0,0};
    return A->si_io(command,6,0,0,100);
}
static void SI4732_SetVolume(uint8_t volume){ hf_property(0x4000,volume); }
static uint8_t SI4732_GetRSSI(void)
{
    const uint8_t cmd[]={0x43,0}; uint8_t response[8];
    return A->si_io(cmd,2,response,sizeof response,100) ? response[4] : 0;
}
