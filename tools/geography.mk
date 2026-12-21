# Optional import from the original published geographic sources. The
# compiled C data are included, so ordinary builds work fully offline.
NE := admin_0_countries populated_places rivers_lake_centerlines lakes
GEOFILES := $(addprefix $(CACHE)/ne_10m_,$(addsuffix .zip,$(NE))) $(CACHE)/forest.zip $(CACHE)/ETOPO5.DOS

$(CACHE)/ne_10m_%.zip:
	mkdir -p "$(CACHE)"
	curl -fL "https://naturalearth.s3.amazonaws.com/10m_$(if $(filter admin_0_countries populated_places,$*),cultural,physical)/ne_10m_$*.zip" -o "$@.tmp" && mv "$@.tmp" "$@"

$(CACHE)/forest.zip:
	mkdir -p "$(CACHE)"
	curl -fL "https://www.fdr.uni-hamburg.de/record/8561/files/MODIS_TERRA_C6_MOD44B__ForestCoverFraction__LPDAAC__GLOBAL__0.5degree__UHH-ICDC__2000-2019__fv0.02.nc.zip?download=1" -o "$@.tmp" && mv "$@.tmp" "$@"

$(CACHE)/ETOPO5.DOS:
	mkdir -p "$(CACHE)"
	curl -fL "https://www.ngdc.noaa.gov/mgg/global/relief/ETOPO5/TOPO/ETOPO5/ETOPO5.DOS" -o "$@.tmp" && mv "$@.tmp" "$@"

geography: $(GEOFILES)
	mkdir -p .build/geo
	for key in $(NE); do unzip -oq "$(CACHE)/ne_10m_$$key.zip" '*.dbf' '*.shp' -d .build/geo || exit 1; done
	unzip -p "$(CACHE)/forest.zip" '*20000305*' > .build/geo/forest.nc
	$(CC) $(CFLAGS) -O2 -ffp-contract=off tools/geography.c -o .build/geography -lm
	.build/geography "$(CACHE)/ETOPO5.DOS"
	cp .build/geo/map.inc $(MAP)
	cp .build/geo/art.inc tools/art.inc
