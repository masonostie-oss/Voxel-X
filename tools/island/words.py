"""Every sign and page of the 1.9.9 tutorial, with their limits checked: a sign holds 4 lines of 15 letters and says at most
12 words; a page has a title and up to 3 lines of 32. {names} become the button set now, tried here with the longest."""
PC=dict(use='RMB',brk='LMB',jump='Space',sneak='Shift',items='E',move='WASD',look='Mouse',cam='V',zoom='Hold C',again='',sprint='Ctrl',name='Mason',lt='Left',rt='Right')
DS=dict(use='L',brk='R',jump='A',sneak='B',items='Items',move='D-pad',look='Stylus',cam='Your face',zoom='Tap Zoom',again='Tap again to stop.',sprint='Up twice',name='Mason')
PAD=dict(use='LT',brk='RT',jump='A',sneak='B',items='Y',move='L stick',look='R stick',cam='V',zoom='Hold R click',again='',sprint='L click',name='Mason')
LONG=dict(use='Delete',brk='Insert',jump='LShift',sneak='RShift',items='Num +',move='Your keys',look='R stick',cam='Your face',zoom='Hold Num Del',again='',sprint='Up twice',name='MMMMMMMMMMMMMMMM'[:15])
VAL=dict(portal='4',days='100',depth_coal='88',depth_copper='48',depth_iron='0',depth_gold='-28',depth_diamond='-72',safe='3')
# key: (what to do, if you're stuck, when it's done: where next)
STOPS=[
('S1','The hall: look, walk, jump','You reach the front door',
 "{move}: walk|{look}: look|{jump}: jump|Then go outside","Jump up the step. The front door is straight ahead.","The wood is down the path, to the west."),
('S2','The wood: break a tree','You hold three logs',
 "Hold {brk} on a trunk until it breaks. Get three.","Aim at the trunk, not the leaves. Don't let go.","Now the Bench: the wing with the green band."),
('S3','Bench: planks, sticks, a table','You make a wooden pickaxe',
 "Make planks, then sticks, then a wooden pickaxe.","Open {items}. The pickaxe needs a table: use this one.","Out by this door, then up to the cliff."),
('S4','The cliff: stone, copper, coal','You hold coal and copper',
 "Your pickaxe digs stone. Take coal and five copper.","Copper has orange specks. Coal has black ones.","The cave gets dark. Make torches first."),
('S5','The cave: light it','You place a torch',
 "Dark in there. A stick and a coal make four torches.","Hold a torch, then {use} on a wall or floor.","The Forge has the red band. Bring your copper."),
('S6','Forge: smelt copper, then iron','You take out an ingot',
 "Raw copper goes on top, coal below. Then wait.","{use} on a furnace opens it. Planks burn too.","Three ingots and two sticks make a pickaxe for iron."),
('S7','Forge: mend a worn-out saw','The saw is whole again',
 "The saw in this chest is worn out. Mend it.","At the table, pick the saw. Repair takes 2 copper.","One cut fells a tree now. Next: the meadow, south-east."),
('S8','The meadow: bread','You eat something you made',
 "Cut gold wheat. Three make bread at a table.","There's a table in the shed. {use} eats the bread.","See the shed? It's missing a wall."),
('S9','The shed: close the wall','It\'s a closed room with a door',
 "Give the shed its last wall, and a door.","Six planks make a door. Planks fill the rest.","No monster can appear in here now."),
('S10','The night: sleep','You wake up',
 "The bed sets your spawn. Red sky? Use it again.","Too early? Take the cart first. Come back at dusk.","Morning! The cart leaves from the violet band."),
('S11','Mobility: cart and boat','You\'re back at the hall by water',
 "Get in the cart, then pull the lever.","{use} gets you in, and out again.","Back home. What's left is on your list."),
]
OTHER=[
('CROSS','The crossroads',"Wood, cliff >|< Meadow|Shed: ahead"),
('ZOOM','Just outside the front door',"{zoom} to see the next sign. {again}"),
('LOOK','The lookout on the cliff',"Somebody signed the chimney. {zoom} to read it."),
('PEEK','The Forge\'s chimney, read from the lookout',"Good eyes!|The cat lives|under the|stairs."),
('C10','The cellar steps',"One zombie. A sword, a torch or a shut door: your pick."),
('C10b','The cellar steps, second hint',"Daylight burns it. A torch by the cage stops more."),
('S11b','The dock',"Take the boat. It goes where you look."),
('S11c','The dock, second hint',"Follow the lamps round the north side."),
('S11d','The landing',"Up the steps to the big doors."),
('LOGIC','The Logic wing\'s glass',"LOGIC|Copper Wire|Opens in 2.1"),
('HARBOR','The Harbor\'s glass',"HARBOR|Ships|Opens in 3.0"),
('END','Outside the big doors',"{name}|The rest is|yours to build."),
('ENDB','Beside the button',"Create your|own world"),
('DOOR','Outside the big doors, while they are shut',"Opens when your|list is done.|Way round: >"),
('DOORB','The same once they are open',"Welcome back|{name}"),
('ENDW','The stone, until every stop is done',"This stone is|waiting for|your name."),
('DONE','A stop that is done, and so is the next',"That's done.|What's left is|on your list."),
('OPEN','The same when all are done',"All done! The|big doors in|the hall are|open."),
('DOORIN','Inside the big doors, while they are shut',"The big doors|open when your|list is done."),
('DOORINB','The same once they are open',"Go on out.|Look for your|name."),
('NOTE','The note in the pipes',"Dear plumber,|it was the cat.|Sorry."),
]
PAGES=[
('Buttons',[('Moving','','{move}: walk. {jump}: jump.','{sprint}: run. {sneak}: sneak.','Sneaking, you never fall off.'),
 ('Hands','','{brk}: break, dig and hit.','{use}: place, open and eat.','Hold {brk} until it breaks.'),
 ('Items','','{items} opens your bag.','Look at yourself with','{cam}.'),
 ('Looking closer','spyglass','{zoom} to see far.','{again}','A spyglass sees even farther.'),
 ('All of them','','(the list the Keys and Gamepad','tabs show, or the DSi\'s buttons)','')]),
('Your first day',[('Wood','oak_log','Hold {brk} on a trunk.','One log makes four planks.','Two planks make four sticks.'),
 ('A table','crafting_table','Four planks make a table.','Bigger things need one near.','Place it, then {use} opens it.'),
 ('Tools','wooden_pickaxe','A pickaxe first: 3 planks and','2 sticks. Then stone, coal and','copper can be dug.'),
 ('Light','torch','A coal and a stick make four','torches. No coal? Burn a log in','a furnace: charcoal works too.'),
 ('Before dark','oak_door','A day is ten minutes long.','Four walls, a roof and a door','keep you safe all night.')]),
('Crafting',[('Ready','crafting_table','Ready shows what you can make','with what you carry. Pick one','and pick it again to make it.'),
 ('More at once','chest','Make all uses up everything.','Quick make, in the bag, has a','row of things you can make now.'),
 ('Finding things','book','Search finds anything by name.','Pick a part to see how that','part is made.'),
 ('Two ways','campfire','Some things have two recipes.','Other way (Swap on the DSi)','shows the next one.')]),
('Tools and repair',[('Which for what','copper_pickaxe','Pickaxe: stone and ore.','Shovel: earth, sand, tilling.','Saw: wood. Sword: monsters.'),
 ('Better ones','iron_pickaxe','Wood, copper, iron, tungsten,','diamond. Each one digs what the','one before it can\'t.'),
 ('The saw','copper_saw','One cut fells a whole wild tree.','Sneak to cut a single log.','It also strips bark.'),
 ('Worn out','STUB','A worn-out tool stays with you','as a stub. It works no better','than a fist until it\'s mended.'),
 ('Repair','copper_ingot','At a table, pick the tool, then','Repair. It takes 1 or 2 of what','it was made of.')]),
('Food and farming',[('Eating','bread','{use} eats the food you hold.','You heal while the food bar','is nearly full.'),
 ('Planting','wheat_seeds','Tall grass gives seeds. A shovel','tills grass with {use}. Then','plant. Water near it helps.'),
 ('Harvest','shears','Gold wheat is ripe. Shears cut','it and plant it again. Three','wheat make a bread.'),
 ('Animals','fence','A fence and a gate make a pen.','Animals wait where you left','them, however far you go.'),
 ('While you\'re away','wheat','Crops, animals and furnaces go','on while you\'re gone, for up to','{days} days.')]),
('Mining',[('How deep','iron_ore','Most coal is near Y {depth_coal}, copper','near {depth_copper}, iron near {depth_iron}, gold {depth_gold}','and diamonds near {depth_diamond}.'),
 ('Your height','compass','Y is your height. It stands by','the map with your place.','The sea is at 75.'),
 ('Digging down','ladder','Never dig straight down: dig','steps. Then there\'s no hole to','fall into, and a way back.'),
 ('Lava','lava_bucket','Lava glows and burns. Pour water','over it from the side, and it','turns to stone.')]),
('Nights and beds',[('Where they appear','spawner','Monsters appear only where it\'s','fully dark, never in light from','a torch or a lamp.'),
 ('A safe room','oak_door','In a closed room with a door','none can appear. Leave it open','and they can walk in.'),
 ('Beds','BED','The first use sets your spawn,','the next one sleeps. Beds work','once the sky turns red.'),
 ('Campfires','campfire','{use} on one sets your spawn.','Rain leaves it burning, running','water puts it out.'),
 ('Sleeping outside','oak_log','You can sleep in the open, but','one night in ten something','wakes you.')]),
('If you die',[('Your grave','GRAVE','Your things wait in a grave, for','as long as it takes. {use}','puts all of it back in place.'),
 ('Finding it','map','The grave is a grey cross on','your map, and the message when','you die says where.'),
 ('Where you wake','compass','At your newest bed or campfire,','or where you began. The compass','points there too.')]),
('Health and armor',[('The bars','apple','Health, food and armor go to','100. Eat to fill food: from 90','up you slowly heal.'),
 ('Falling','FEATHER','{safe} blocks down is safe. Past it','each block costs 5. Water','breaks any fall.'),
 ('Armor','copper_chestplate','Five materials, as for tools.','A full set guards 20 of 100 in','wood, 20 more each step up.'),
 ('Keeping warm','leather_chestplate','Powder snow freezes you. Leather','clothes keep the cold out, and','never wear out.')]),
('Getting around',[('Maps','map','Your map fills in as you walk.','Hold a paper map to see it big.',''),
 ('Boats','boat','Five planks. It goes where you','look. Hit it a few times and it','comes back to you.'),
 ('Minecarts','minecart','Rails go down by themselves. A','powered rail with a lever starts','a cart and keeps it going.'),
 ('Signal flares','signal_flare','{use} sends one up. It burns','red for half a minute, and the','map shows where it is.'),
 ('Portals','obsidian','A door frame of obsidian, 4 wide','and 5 high, lit with flint and','steel. 1 block there is {portal} here.')]),
('Copper Wire (from 2.1)',[('Wire','copper_ingot','(written with 2.1)','','')]),
]
import re,sys
def sub(t,d):
    for k,v in {**VAL,**d}.items(): t=t.replace('{%s}'%k,v)
    assert '{' not in t,t
    return t
def wrap(t,d,n=15):
    if '|' in t: return [sub(l,d) for l in t.split('|')]
    out=['']
    for w in sub(t,d).split(' '):
        if len(out[-1])+len(w)+(1 if out[-1] else 0)<=n: out[-1]+=(' ' if out[-1] else '')+w
        else: out.append(w)
    return out
def words(t): return len(re.findall(r"[A-Za-z0-9'{}-]+",t.replace('|',' ')))
bad=0
def chk(key,t):
    global bad
    for nm,d in(('PC',PC),('DSi',DS),('pad',PAD),('long',LONG)):
        L=wrap(t,d)
        if len(L)>4 or any(len(l)>15 for l in L): bad+=1; print('SIGN',key,nm,L)
    if words(t)>12: bad+=1; print('WORDS',key,words(t),t)
if __name__=='__main__':
    for s in STOPS:
        for i in(3,4,5): chk(s[0]+' abc'[i-2],s[i])
    for k,_,t in OTHER: chk(k,t)
    n=by=0
    for tp,ps in PAGES:
        for p in ps:
            n+=1; by+=sum(len(x)+1 for x in p)
            for l in p[2:]:
                for nm,d in(('PC',PC),('DSi',DS),('pad',PAD),('long',LONG)):
                    if len(sub(l,d))>32: bad+=1; print('PAGE',tp,p[0],nm,len(sub(l,d)),sub(l,d)); 
    ns=sum(len(s[i])+1 for s in STOPS for i in(1,2,3,4,5))+sum(len(o[2])+1 for o in OTHER)
    print('pages',n-1,'bytes',by,'sign bytes',ns,'problems',bad)
