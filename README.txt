DESKTOP DOG
A dog that lives along the bottom edge of your screen.

START
  Run DesktopDog.exe. Nothing needs installing, and no administrator rights are needed.
  To add it to the Start menu, right-click Install.ps1 and choose Run with PowerShell.
  If Windows blocks the script, open PowerShell in this folder and run:
      powershell -ExecutionPolicy Bypass -File .\Install.ps1
  Windows SmartScreen may warn about the app, because it is not signed.
  Uninstall.ps1 removes it again and keeps your dog's save file.

SHORTCUTS (change them in Settings)
  Ctrl+Alt+T   Throw a treat           Ctrl+Alt+B   Throw the toy
  Ctrl+Alt+F   Food bowl               Ctrl+Alt+C   Call your dog
  Ctrl+Alt+W   Water bowl              Ctrl+Alt+H   Hide or show
  Ctrl+Alt+S   Settings                Ctrl+Alt+N   Throw a snowball
  Ctrl+Alt+P   Throw a water balloon
  Hold the treat, snowball, or balloon keys down to keep throwing.

WITH THE MOUSE OR A FINGER
  Pet      Rest the pointer on the dog for a moment, then hold and stroke. Head, chest, back,
           belly, paws, nose, and tail each get their own reaction.
  Throw    Drag the toy and let go.
  Tug      Take hold of the toy while it is in the dog's mouth, and pull. Usually it pulls back.
           Keep pulling, or yank, and it loses its grip. Let go first and the dog has won.
           Now and then it simply gives the toy up.
  Menu     Right-click the dog, or its icon near the clock. Pause and Exit are there too.

TREATS, SNOWBALLS, AND WATER BALLOONS
  - Throw as many treats as you like. The dog eats them one after another, and up to 200 can
    lie on the floor at once. "Throw a handful of treats" is in the right-click menu.
  - Snowballs come in small, medium, large, and giant. Pick one from the right-click menu, or
    set what the shortcut throws in Settings > Behavior. "A flurry of all sizes" throws ten.
  - They fly from the pointer if it is on the dog's screen, and otherwise from the side.
  - Snow sticks to the coat until the dog shakes it off, then melts. A giant one bowls the dog
    over for a moment.
  - Water balloons come in small, medium, and large, and in six colors. Pick a size from the
    menu or in Settings > Behavior. "A whole bucketful" throws eight. They burst and soak the
    coat where they hit. The dog shakes most of the water off, and the rest dries in a minute
    or two. A large one bowls it over.
  - It is all a game: neither snow nor water makes the dog unhappy.

GOOD TO KNOW
  - Clicks pass through to your windows unless the pointer is resting on the dog or its toy.
  - The dog sometimes walks off the screen. It always comes back, or you can call it.
  - It sleeps more at night, and light touches may not wake it.
  - Nothing bad happens if you ignore it. Hunger and thirst never harm the dog.
  - It hides, and stops drawing, while a full-screen app is in front.
  - Sounds are off from 22:00 to 07:00 unless you change the quiet hours.

PERFORMANCE
  Settings > Display has Battery, Balanced, High, and Ultra. Balanced suits most PCs.
  Ultra uses the faster GPU if your PC has two, which drains a laptop battery sooner.
  Measured figures are in PERFORMANCE.txt.

FILES
  Settings and your dogs' moods: %LOCALAPPDATA%\DesktopDog\dog.ini
  Delete that file to start over. Settings > Profiles saves a copy anywhere you like.

KNOWN LIMITS
  - On a touch screen, the first tap on the dog may reach the window behind it. The second pets.
  - Going behind a window hides the dog where that window is, but does not account for a third
    window lying between them.
  - Sounds are made by the app, not recorded from real dogs.
