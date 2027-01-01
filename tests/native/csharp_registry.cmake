# VSIM-M10-QUAL-349. Keep omissions visible before compiling any model.
# Use cmake -P on this file alone to validate registration and selection.
cmake_minimum_required(VERSION 3.22)
set(registered_probes
  defaultformals
  startupedge startuplogic runseed checkedlogic widewaits enumargs fourarrays fourcalls forceargs
  vectorbounds
  typedkeys
  staticlocals calleffects classconstants localqueries discardedrecursion recordarrays objectarrays packedproperties instancefields selffeeding
  returnstorage
  looplifetime
  arrayinitcall
  mapinitcall
  recordfind
  objectkey
  textfold
  sequenceset
  callset
  handlefind
  projectfold
  queryinit
  textlocator
  enumbits
  enummapfmt
  sparsecursor
  sparsequery
  fmtzero
  textwidth
  widestringcast
  atomsign
  byteliteral
  sparseseek
  constformat
  sparserows
  classmatrix
  constrecord
  consttext
  constaxes
  foreachflow
  memberaxis
  filtered caller graph alignment tuple scoped associative
  widemap entries iterator handles state corrupt sets
  choices joins nulldraw nullmethod callbacks nested
  cyclic badcycle modes badmode sharedmode
  sharedcycle guardedpin powers mixedgraph chain
  badchain members wholeunique objectarray
  queuebounds shiftlimit wideshiftlimit objectpins previous
  contractclass badcontractclass widecycle largecycle reductions
  dispatch family childcycle structvalue distguard
  disttables badtable tailseq publicflat publicflat_4state flatnets flatnets_4state vpiobjects rootaccess systemc savedmodel timeprint equalchoice queuegrowth vpilate vpimemory
  ragged rowstate rowsize rowrecursion livestate baddefault missingqueue
  forevernested mixedforeach badtypednew externdefault typednew pkgextern unitimports
  wordkey externfactory externtype externmethod inheritedtype methodexit methodfork
  badmethodfork forwardstatic arraydrive appliedbase nestedbase puredispatch purewidth
  qualifiedports classreach livehelper scopemap aliaskey mixed formalbase
  classpair classpattern classforward classconst factory enumdraw genbank
  rootscope badroot wordinit paramslice instanceparts modulelanes ifacelanes
  ifacesplit modportalias foreverexit enumpattern queueinput enumpath enumframe
  enumorder enumlabel enumkey keycasts keyparam forwardtype concreteclasses
  qualifiedstatic staticowner classconfig classactuals schema placement typekeys
  ifacebits recordinit packedrecord badextent recordslice ifacescope ifaceview
  typechain recordarray delayedif castmask inheritedif rowbind iftype
  aliasreturn typedparams arrayslots staticrows packedclock packedfields fixedpatterns
  eighttargets recordqueue badrecordqueue fixedrows arrayfold badalloc realloc
  rowvalues aliasrows tuplemap rowshapes livequery liverows slices
  enumlanes enumdependency bounded nullcast badcasttask locator rekey
  baddomain castdomains overlay badoverlay shrink rowslice portslice
  paircall handlemap widemapops recordmap enummap wildkeys nestedif
  labels hierarray ifshape generic projection poscopy fixedinit
  tristate
  mapalias typedmap aliasstate opengrowth grid badgrid
  packedset widepackedset rowdomain badrowdomain guardtree cyclicguard elementorder
  badelementorder tuples shapes words wordbudget wordcast retained
  badretained columns protected stream each rows soft
  graphstate methods bits pure badpure externals resetx
  generalsched arraydelay finishstep firstevent dottedcalls functask arraylocals untimedmailbox recordhandle modportexport disablegenerate
  settleloop
  looppasses
  settleskip
  portrace
  savestate
  manyprocesses
  deepnest
  widejoin
  manylevels
  splitfold
  plainstarts
  copyread
  onlychanged
  buspieces
  splitblocks
  splitkeeps
  consttables consttableonly waitskip manyclocks manyedges wholearrays manymemories latestores plaindelays manyparts splitbus sharedreset localwires
  partlydriven processseeds wildconst wildparts wildrepeat
  splitflow wholebits boolasserts trackedasserts vacuouspass vacuousnested checksthathold partlist callorder clockingsteps vifclocking clockingdrives clockingparts implicitlists
  rowinitials taskstores taskloops rowstarts elementrepeats mapcopies rowparts fieldstreams sequencevalues interfacecounters constructordefaults clockingorder outsideindexes outsideindexes_4state tolerances netdrivers_4state changewaits_4state plaintypes_4state forces_4state files_4state blockarrays argumentcopies arrayarguments_4state arrayresults assertions_4state timeformats timeformats_4state arrayresults_4state mixeddrivers_4state scopesolve leftbound memberpatterns objectrows argumentpatterns earlierdefaults impliedsuper offsetnets sharedsample distantbases streamrest eventplaces interfacepatterns patternplaces patternarguments patternfields containerpatterns maprows viewselects viewparts arraychoices interfacequeues latepatterns textvalues textlists recordmaps interfaceloops interfacetexts realsequences arrayrows bracedvalues constantarrays storedconstants rowpatterns wholeconstants packagerows arraysinlists insidearrays staticclassarrays classarrayconstants memberqueries streamrows arraycallresults nestedstarts constantlabels calledenums arrayformals classparameterarrays constraintarrays rowportions rowqueues queuedrecords enumrows propertypaths packedmembers loopregisters longresets releasededges longsettles manysettles constparts typedrows innernets instancelanes neversettles_logic neversettles_arrays neversettles_delays neversettles_events neversettles_forces neversettles_divided dividedsettles forcedplaces forcedfields forcedbits fieldwakes objectlogic laterwidths laterblocks waitingclock viewarrays mappatterns constantsizes importlocal importbodies importrules hiddennames calledscope parenpatterns patterncompare portsigns nesteddefaults arrayconstants recordelements inheritedarrays innernames realconstants alwaysprocesses suspendedalways ascendingfields
  signedparts intresults defaultparts onesigned doublewidth portpatterns partpatterns buspatterns busarrays
  consttypes constranges constpatterns constsizes enumsigns selfsized laterdefault genvarsigns importedtop instanceslices arraywaits calledparts constupdates
  hiersigned
  idleclocks idlepins sinkchain idleorder idlestart idledelay idleactions idlereports forcegroups learnedgroups
  directregs outlinedregs paddedregs viflogic manyregs latchcommit twowriters actioncommit startmarks startmany
  partloops dividedloop partlyloop foldedreads recordfields chosenfields errorport followtests smallfields wholedefault
  startvalues startvalues_4state startclock_4state ownvalues_4state
  sharedcode sharedwire startlatch startlatchslot portarrays portnumbers bitproduct searchloops
  forceskip forcewake forcecopies forcefields wakeups
  loopvec loopblock looparr loopcall unreadvars decided pieceofpiece dividedbits manyactions
  bigregs samestore quietstores rowbits heavycell farwriters
  quietclock briefsteps
  clocksteps clocknba waitloops
  delayedassigns delayedclock
  elementparts elementparts_4state
  changewatch clockedges earlywrites tiedoff tiedasserts tiedforce tiedwrites tiedexport tiedvpi tiedroot tiedsaved tiedtrace tied_4state
  countedloops widework vectorloops
  sharedcopies
  foldedwires
  latetarget
  quotient splitquotient uniqslots memberread statecheck badcheck
  wildstate badwild wildsweep binary64 badrealkey empty forwarded
  typebase functionbounds functioncycle scopeset seeded badseed process
  forkstate detached badfork proctimed procfinal
  sequence ordered unsigned frontfix backfix impure stop quiescent
  forcerelease forcechain lateclocks actionblocks shownblocks rootnames lateinstance lateparts forcepattern autoarrays realtext latcharrays sameinputs farindex farindex_4state casts_4state insidewidths insidewidths_4state constantfill_4state timedstores callmembers forkrefs wholewaits sequenceevents ifacearguments instancearrays constantrecords wideslices looplocals delayedges specparams nestedparams sliceforce settlereads covergroups covergroupforms crossbins covergroupcounts pastenable sampledclocks pastinitial globalclock bindlist nettypes letscopes textcharacters timeliterals classcovergroups moduleclasses nestedprops disablecurrent disableearly
  changeblocks badforce procassign badprocstmt namedfork_sync baddisable
  alias_live priorityb badargs coro_fork_disable coro_4state_reject
  realargs killedwait
  rowargs dpimarshal remotepacked exportsettle eventvalue embeddedc
  wave227_2state wave227_4state uniqueif_fail wave230_2state wave230_4state
  streamfit textcalls ifacehandles ifacesched genclass statictask classevents
  pulls consolidated insidebounds_4state xvalues_4state unique0_fail unique0_fail_4state
  objectprint hiermembers eventorder portnets svaforms
  forcelive settledchecks cycledelays attempts assertcontrol disableiff combeffects
  localarrays recordvalues displaytext vifmember
  recordindex rowslices portelements observedclock recordtext recordrows streambits sampledclock
  mixedwrites modelstats wavescope wavechanges wavechanges_4state wavecontrol objectnba
  mathformats storedtwo_4state strongdelays
  constvectors vectorpatterns ifacerecords onebitvector startupwaits upwardnames partforces forceloops widepast longchains alwaysprocess largeloop gatedclocks longconcat forkarrays
  libstrings libclasses libarrays librandom libresults libforks softbases
  solverobjects solverrules solverforms solverlists solverelements solverlegal
)

function(check_probe_list variable)
  set(seen)
  foreach(name IN LISTS ${variable})
    if(NOT name MATCHES "^[A-Za-z0-9_]+$" OR name IN_LIST seen)
      message(FATAL_ERROR "Duplicate or invalid probe '${name}' in ${variable}")
    endif()
    if(NOT name IN_LIST registered_probes)
      message(FATAL_ERROR "Unregistered probe '${name}'")
    endif()
    if(NOT EXISTS "${CMAKE_CURRENT_LIST_DIR}/csharp_${name}.sv")
      message(FATAL_ERROR "Missing source for probe '${name}'")
    endif()
    list(APPEND seen "${name}")
  endforeach()
  list(LENGTH seen count)
  if(count EQUAL 0)
    message(FATAL_ERROR "Empty probe selection in ${variable}")
  endif()
endfunction()

check_probe_list(registered_probes)
file(GLOB sources RELATIVE "${CMAKE_CURRENT_LIST_DIR}" "${CMAKE_CURRENT_LIST_DIR}/csharp_*.sv")
# This is a separate Icarus oracle, never a packed VeloSim probe.
list(REMOVE_ITEM sources csharp_power_reference.sv)
foreach(source IN LISTS sources)
  string(REGEX REPLACE "^csharp_(.+)[.]sv$" "\\1" name "${source}")
  if(NOT name IN_LIST registered_probes)
    message(FATAL_ERROR "Unregistered source '${source}'")
  endif()
endforeach()

# CTest supplies no selection. Focused invocations still validate the full
# registry before selecting their subset, and identify it in the log.
set(selected_probes ${registered_probes})
list(LENGTH registered_probes total)
if(DEFINED VELOSIM_CSHARP_PROBES)
  check_probe_list(VELOSIM_CSHARP_PROBES)
  set(selected_probes ${VELOSIM_CSHARP_PROBES})
  list(LENGTH selected_probes count)
  message(STATUS "Focused C# selection ${count}/${total} probes")
else()
  message(STATUS "Full C# selection ${total} probes")
endif()
