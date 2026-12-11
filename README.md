# ReflexBoost.asi - forces NVIDIA Reflex On + Boost, even when frame generation locks it to "On"

## CYBERPUNK 2077

  Needs CET's ASI Loader.  
  Put ReflexBoost.asi in: \<game\>\\bin\\x64\\plugins\\  

## THE WITCHER 3 REMASTERED

  Needs an ASI loader (Ultimate ASI Loader, github.com/ThirteenAG/Ultimate-ASI-Loader).  
  Put ReflexBoost.asi in \<game\>\\bin\\x64_dx12\\  

## OTHER DX12 GAMES

  Needs an ASI loader (Ultimate ASI Loader, github.com/ThirteenAG/Ultimate-ASI-Loader).  
  Put ReflexBoost.asi next to the games actual .exe or where the ASI loader expects it.  

### CHECKING IT WORKS

  After launching, ReflexBoost.log appears next to the .asi. You want lines like:  
    Game asked: LowLatency=1 Boost=0 ...  ->  sent: LowLatency=1 Boost=1  
  If you only see "Hook active" and nothing after, toggle frame gen or Reflex in the menu once.  

### SETTINGS (ReflexBoost.ini, created on first run)

  ForceLowLatency=1   keep Reflex on even if the game turns it off  
  ForceBoost=1        force Boost  
  MinIntervalUs=0     minimum time in microseconds between new frames, basically a reflex based frame limiter, which in most games yield better frametime jitter than the in-game limiter. it is however, not needed for most games that use Reflex as the driver sets it itself  
  Log=1               set 0 to disable the log  

### 3rd PARTY _all respective 3rd party licenses apply!_

  MinHook library courtesy of <https://github.com/tsudakageyu/minhook>  
  MemoryModule library courtesy of <https://github.com/fancycode/MemoryModule>  
