# RECIPES: the format of the recipe data (tools/dishes.py)

`tools/dishes.py` is plain Python data. `tools/mk_data.py` reads it and writes `rc_data.c` (the tables of the app).
The text is Hebrew (UTF-8). The comments are English (ASD-STE100).

## The tables

```python
AREAS = ['veg', 'herb', 'meat', 'fish', 'dairy', 'bakery', 'grain', 'spice', 'pantry', 'sweet', 'nuts', 'frozen']
UNITS = ['g', 'kg', 'ml', 'l', 'cup', 'tbsp', 'tsp', 'pc', 'clove', 'bunch', 'pinch', 'can', 'pkg', 'slice',
         'handful', 'taste']
KITCHENS = {'mar': 'מרוקאי', 'irq': 'עיראקי', 'kur': 'כורדי', 'yem': 'תימני', 'per': 'פרסי', 'tun': 'תוניסאי',
            'lub': 'לובי', 'ash': 'אשכנזי', 'arb': 'ערבי', 'bal': 'בלקני', 'tlv': 'תל אביבי'}
KINDS = {'soup': 'מרקים', 'main': 'עיקריות', 'side': 'תוספות ורחוב', 'bake': 'מאפים', 'sweet': 'קינוחים'}
TECH = ['chop', 'saute', 'fry', 'deepfry', 'simmer', 'boil', 'bake', 'roast', 'knead', 'roll', 'shape', 'stuff',
        'mix', 'blend', 'grill', 'soak', 'rice', 'rest', 'layer', 'serve', 'stir', 'syrup', 'spice', 'season']

# ING: the shop name of each ingredient key (the shop list joins the same key + unit of many dishes)
ING = {
    'onion': ('בצל', 'veg'),
    ...
}

DISHES = [
    dict(id='hraime', name='חריימה', kitchen='lub', kind='main', serves=4, total=50, active=25, level=2,
         intro='...', tip='...',
         ings=[('fish', 6, 'pc', 'פרוסות לוקוס בעובי 3 ס"מ'), ('garlic', 10, 'clove', ''), ...],
         steps=[dict(t='...', i=['garlic', 'oil'], m=0, k='saute'), ...]),
    ...
]
```

## The rules of each field

- `id`: a-z and `_`, 12 characters at most, unique.
- `name`: the Hebrew name, 18 characters at most (it is the title of a card).
- `serves`: the number of people of the base amounts. `total` / `active`: minutes (the whole time; the hands-on time;
  a night of slow cooking counts in `total`).
- `level`: 1 = medium, 2 = advanced, 3 = expert.
- `intro`: one Hebrew sentence of 60-110 characters: what the dish is and why it is special.
- `tip`: one Hebrew sentence of 40-110 characters: the secret of the dish (or '').
- `ings`: a list of tuples `(key, qty, unit, detail)`.
  - `key`: a key of `ING` (one key = one shop item; 'onion' in all dishes).
  - `qty`: a number (int or float: 0.5, 0.25, 1.5 ...) or `None` (with the unit `'taste'`).
  - `unit`: a code of `UNITS`. 'pc' = a piece ('יחידה'); 'clove' = a clove of garlic; 'taste' = "to taste" (no qty).
  - `detail`: the text in the dish page after the name, 0-40 characters (the cut, the size, a choice). '' = none.
  - The amounts are for `serves` people, correct and real. The app scales them (x N / serves).
- `steps`: a list of dicts.
  - `t`: the Hebrew text of the step, 40-170 characters, one or two short sentences. The cook reads it from 1 m.
    Give the heat level, the visual sign of "done", and the time ("8-10 דקות", "עד שהבצל שקוף וזהוב").
  - `i`: the ingredient keys that this step uses (they show on the step screen). [] = none.
  - `m`: the minutes of a timer of this step (0 = no timer). A timer only where the cook waits (a bake, a simmer, a
    rest, a soak in hours = minutes: 8 hours = 480).
  - `k`: a code of `TECH` (the picture of the step).
- Hebrew text rules: no parentheses (the screen mirrors them badly: use a comma or a dash), the numbers in digits
  ("180 מעלות", "2-3 דקות"), the degree sign is the word "מעלות". Use only these signs: `. , : - ' "` and the
  Hebrew geresh/gershayim as ASCII `'` and `"` (ק"ג, צ'ילי).
