// One offline viewer for the second pass. No fetch() under file://.
const n=Number(document.querySelector('main').dataset.site);
const site=sites[n-1],previous=sites[n-2],next=sites[n%sites.length];
const number=site.id.slice(0,2), file=site.id.slice(3)+'.png';
document.querySelector('main').innerHTML=`
<header>
 <div><small><a href="../../index.html#${n}">← Берега Тихого озера</a> &nbsp; / &nbsp; Место ${number} из 19</small><h1>${site.name}</h1></div>
 <nav aria-label="Режим просмотра">
  <button data-show="game" aria-pressed="true">В игре</button>
  <button data-show="ref" aria-pressed="false">С референсом</button>
  <button data-show="pair" aria-pressed="false">До и после</button>
  <button data-show="early" aria-pressed="false">Первый вариант</button>
 </nav>
</header>
<figure class="solo">
 <img id="current" src="${file}" alt="${site.name}, вид с озера">
 <img id="guide" src="../../${site.id}_Reference.png" alt="Референс">
 <div id="rule"></div><figcaption><span id="left">Референс</span><span id="right">В игре</span></figcaption>
 <input aria-label="Положение границы сравнения" type="range" min="0" max="100" value="50">
</figure>
<footer>
 <span id="hint" aria-live="polite">${site.caption}</span>
 <a id="full" href="${file}">Открыть в полном размере ↗</a>
</footer>
<section aria-label="${site.name} с разных ракурсов">
 <article><a href="Detail.png"><img src="Detail.png" width="640" height="360" alt="">Кромка берега ↗</a></article>
 <article><a href="Walk.png"><img src="Walk.png" width="640" height="360" alt="">Выход к воде ↗</a></article>
 <article><a href="Cast.png"><img src="Cast.png" width="640" height="360" alt="">С места заброса ↗</a></article>
</section>
<footer><nav><a href="../../${site.id}_Reference.png">Референс ↗</a><a href="Before.png">До ↗</a><a href="../../${site.id}_Bank.png">Ранний кадр ↗</a></nav>
 <nav><a href="../../${previous.id}/Game/index.html">← ${previous.name}</a>
 <a href="../../${next.id}/Game/index.html">${next.name} →</a></nav>
</footer>`;
const byId=id=>document.getElementById(id);
const figure=document.querySelector('figure'),range=document.querySelector('input');
const modes=document.querySelectorAll('[data-show]');
const views={
 game:[file,null,'',site.caption],
 ref:[file,'../../'+site.id+'_Reference.png','Референс','Слева референс, справа кадр из игры. Передвиньте разделитель мышью, пальцем или стрелками клавиатуры.'],
 pair:[file,'Before.png','До','Оба кадра сняты с одной точки в 09:12 при одинаковой облачности и ветре.'],
 early:[file,'../../'+site.id+'_Bank.png','Первый вариант','Исходный берег и сегодняшний вид. На раннем кадре ракурс и погода отличаются.']
};
function show(mode){
 const [current,guide,left,hint]=views[mode];
 for(const b of modes) b.setAttribute('aria-pressed',String(b.dataset.show===mode));
 byId('full').href=byId('current').src=current;
 byId('hint').textContent=hint;
 figure.classList.toggle('solo',!guide);
 if(!guide) return;
 byId('guide').src=guide;
 byId('guide').alt=byId('left').textContent=left;
 byId('right').textContent=mode==='ref'?'В игре':'После';
 range.value=50;
 figure.style.setProperty('--split','50%');
}
range.addEventListener('input',()=>figure.style.setProperty('--split',range.value+'%'));
for(const b of modes) b.addEventListener('click',()=>show(b.dataset.show));
const initial=location.hash.slice(1);
if(Object.hasOwn(views,initial)) show(initial);
