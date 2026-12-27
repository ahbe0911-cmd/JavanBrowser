# Catalog validation (2026-12-20)

This is a curated starter catalog, not an exhaustive directory of every Iranian
service. The build-time test validates HTTPS, unique IDs/URLs, and category
membership. It does not submit credentials, CAPTCHA or payment details. Some
Iranian endpoints return access denied or are inaccessible outside Iran;
a source-supported URL is not a guarantee of live service availability.

## New sources and destinations
| Service | Destination | Evidence / status |
|---|---|---|
| Mikhak | https://mikhak.mfa.gov.ir/ | Live official landing page returned |
| Sabt Man | https://my.ssaa.ir/ | [Agency guide (mirror)](https://www.taksafir.com/wp-content/uploads/2023/08/1396733622myssaa-help.pdf); live access unavailable |
| Sahim | https://sahim.sabteahval.ir/ | Government host returned HTTP 403; local access required |
| Hemayat | https://hemayat.mcls.gov.ir/ | Ministry domain; service availability unconfirmed |
| Post tracking | https://tracking.post.ir/ | Postal domain; live access unavailable |
| Comprehensive trade | https://www.ntsw.ir/ | Published domain; live access unavailable |
| Insurance | https://www.centinsur.ir/ | Published agency domain |
| Health insurance | https://eservices.ihio.gov.ir/esc/ | [Agency announcement reported by media](https://www.pezeshkanoghanoon.ir/000206170021152/) |
| Company registration | https://my.ssaa.ir/portal/company | Agency guide cited above |
| Codal | https://www.codal.ir/ | [Market education guide](https://econclinic.com/mag/education/codal-guide/) |
| Post complaints | https://eop.post.ir/ | [Published portal guide](https://irantahsil.org/) |
| Military service placement | https://amriye.msrt.ir/ | Ministry domain, [announcement reporting](https://www.ekhtebar.ir/) |
| Simin | https://simin.hadafmandi.ir/ | Published government organization domain |
| Travel currency | https://travel.ice.ir/ | [Central exchange announcement as reported](https://newsmedia.tasnimnews.ir/fa/news/1404/09/12/3462654/) |
| Hajj | https://my.haj.ir/ | [Organization announcement as reported](https://newsmedia.tasnimnews.ir/fa/news/1405/09/11/3763773/) |
| Pension services | https://eservices.cspf.ir/Auth-api | Published organization domain |
| Education certificates | https://emt.medu.ir/ | [Ministry announcement as reported](https://www.tasnimnews.ir/fa/news/1399/08/26/2390258/) |
| TTAC | https://www.ttac.ir/ | [Food and drug agency announcement as reported](https://www.pezeshkanoghanoon.ir/050823151044714/) |
| Employment | https://shoghl.mcls.gov.ir/ | [Ministry announcement as reported](https://armaneghtesadi.com/861512/1402/09/21/) |
| Khodnevis | https://khodnevis.mrud.ir/ | Ministry domain; published portal guide |
| Civil registration | https://ncr.ir/ | Published organization domain |
| University certificate | https://codesehat.ir/ | [Embassy announcement](https://t.me/s/sefaratberlin/3044) |

## Messenger URLs
Rubika, Eitaa and Bale link directly to their web clients from their official
sites https://rubika.ir/, https://eitaa.com/ and https://bale.ai/.
Shad's https://web.shad.ir/ is documented in public guides, but live access
could not be verified in the research environment. Native windows use responsive
Chromium, not Safari or iOS emulation. No authenticated user tests were performed.
