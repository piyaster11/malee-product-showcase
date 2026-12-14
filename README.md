# Malee Product Showcase — 3D Pop-Art Mockup

Concept mockup of malee.co.th product categories (Fruup-style 3D pop-art). Product copy from malee.co.th (EN/TH). Official pack artwork unaltered. No prices. Not the official Malee website.

- **Coconut Water** (live): 3 lines / 6 packs, nutrition tables read from the official pack labels.
- **Fruit Juice** (live): all 16 SKUs (Malee Premium 8, Signature 3, Tropical 5) / 26 official packs, sub-line filter, EN/TH.
- **Canned Fruit** (live): all 14 SKUs on malee.co.th/product-category/canned-fruit/ (Malee 8, First Choice 3, Farmer 3) / 21 official cans (20 oz, 8.25 oz, 6 oz), brand sub-line filter, EN/TH.
- My box: mix Coconut Water, Fruit Juice and Canned Fruit in one 6-pack tasting box (saved on device; older saved boxes still load).

Live: https://piyaster11.github.io/malee-product-showcase/
Direct Canned Fruit link: https://piyaster11.github.io/malee-product-showcase/?category=canned-fruit (also `#canned-fruit`, `&flavor=<slug>&size=<oz>`, `&line=malee|first-choice|farmer`)
Direct Fruit Juice link: https://piyaster11.github.io/malee-product-showcase/?category=fruit-juice (also `#fruit-juice`, `&flavor=<slug>&size=<ml>`, `&line=premium|signature|tropical`)

3D splash layers are rendered with the C++17 SDF raymarcher in `renderer/renderer.cpp` (`renderer/render_fruit.sh` renders the 5 Fruit Juice flavour families × 2 pack sizes; `renderer/render_canned.sh` renders the 7 Canned Fruit syrup families — longan, lychee, rambutan, fruit cocktail, toddy palm, water chestnut, rambutan + pineapple — for tall and squat 6 oz cans).
