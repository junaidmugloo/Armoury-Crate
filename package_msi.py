"""Build a self-contained per-user MSI with the Windows Installer APIs."""
from pathlib import Path
from ctypes import WinDLL, c_uint, c_void_p, byref
from uuid import uuid4
from subprocess import run
import os

root = Path(__file__).resolve().parent
work = root / '.build' / 'msi'
work.mkdir(parents=True, exist_ok=True)
os.chdir(work)
msi = WinDLL('msi.dll', winmode=0x800)
version = '2.3.0'
output = root / 'ArmoryLite-Setup.msi'
product = '{AAC4D410-1D5A-4E3B-B23D-63FF75D0CA6D}'
component = '{8F815746-BB9F-47E9-A027-21902D35021C}'
upgrade = '{56446BBF-1A4A-4727-A512-B5E8CBD1F535}'

def check(code):
    if code:
        raise RuntimeError(f'Windows Installer returned {code}')

def table(name, columns, types, keys, rows):
    columns, types = columns.split(), types.split()
    assert len(columns)==len(types), name
    lines=[columns, types, [name]+keys.split()]
    for row in rows:
        assert len(row)==len(types), (name,row)
        lines.append(row)
    (work/(name+'.idt')).write_bytes(''.join('\t'.join(map(str,r))+'\r\n' for r in lines).encode('ascii'))
    try:
        check(msi.MsiDatabaseImportW(db, str(work), name+'.idt'))
    except RuntimeError:
        print('Error importing', name)
        raise

files=[('App','ARMORY~1.EXE|ArmoryLite.exe',root/'ArmoryLite.exe'),
       ('Notices','NOTICES.TXT|Notices.txt',work/'Notices.txt')]
files[1][2].write_text('\n\n'.join(p.read_text(encoding='utf-8',errors='replace')
    for p in sorted((root/'licenses').iterdir()) if p.is_file()),encoding='utf-8')
ddf=['.OPTION EXPLICIT','.Set CabinetNameTemplate=app.cab','.Set DiskDirectoryTemplate=.',
     '.Set CompressionType=MSZIP','.Set Cabinet=on','.Set Compress=on','.Set MaxDiskSize=0']
for file_id, name, path in files:
    ddf.append(f'"{os.path.relpath(path,work)}" {file_id}')
Path('package.ddf').write_text('\n'.join(ddf)+'\n',encoding='ascii')
run(['makecab.exe','/F','package.ddf'],check=True,stdout=-1)

db=c_uint()
check(msi.MsiOpenDatabaseW(str(work/'setup.msi'),c_void_p(3),byref(db)))
info=c_uint()
check(msi.MsiGetSummaryInformationW(db,None,20,byref(info)))
for key,value in {1:1252,2:'Installation Database',3:'Armory Lite',4:'Armory Lite',
                  5:'Installer',7:'x64;1033',9:'{'+str(uuid4()).upper()+'}',14:500,15:10,19:2}.items():
    if isinstance(value,int):
        check(msi.MsiSummaryInfoSetPropertyW(info,key,2 if key==1 else 3,value,None,None))
    else:
        check(msi.MsiSummaryInfoSetPropertyW(info,key,30,0,None,value))
check(msi.MsiSummaryInfoPersist(info))
msi.MsiCloseHandle(info)
table('Property','Property Value','s72 l0','Property',[
    ('ProductCode',product),('UpgradeCode',upgrade),('Manufacturer','Armory Lite'),
    ('ProductName','Armory Lite'),('ProductVersion',version),('ProductLanguage','1033'),
    ('INSTALLLEVEL',1),('ARPNOMODIFY',1),
    ('SecureCustomProperties','ARMORY_OLD;ARMORY_NEW'),('ARPPRODUCTICON','armory.ico')])
table('Upgrade','UpgradeCode VersionMin VersionMax Language Attributes Remove ActionProperty',
      's38 S20 S20 S255 i4 S255 s72','UpgradeCode VersionMin VersionMax Language Attributes',[
      (upgrade,'2.0.0',version,'',256+1,'','ARMORY_OLD'),
      (upgrade,version,'','',2,'','ARMORY_NEW')])
table('Directory','Directory Directory_Parent DefaultDir','s72 S72 l255','Directory',[
    ('TARGETDIR','','SourceDir'),('LocalAppDataFolder','TARGETDIR','.'),
    ('UserPrograms','LocalAppDataFolder','Programs'),('INSTALLDIR','UserPrograms','ARMORY~1|Armory Lite'),
    ('ProgramMenuFolder','TARGETDIR','.'),('StartupFolder','TARGETDIR','.')])
table('Component','Component ComponentId Directory_ Attributes Condition KeyPath',
      's72 S38 s72 i2 S255 S72','Component',[('Main',component,'INSTALLDIR',260,'','InstalledMarker')])
table('Feature','Feature Feature_Parent Title Description Display Level Directory_ Attributes',
      's38 S38 L64 L255 I2 i2 S72 i2','Feature',[('AppFeature','','Armory Lite','Laptop controls',1,1,'INSTALLDIR',0)])
table('FeatureComponents','Feature_ Component_','s38 s72','Feature_ Component_',[('AppFeature','Main')])
table('File','File Component_ FileName FileSize Version Language Attributes Sequence',
      's72 s72 l255 i4 S72 S20 I2 i2','File',[
          (key,'Main',name,path.stat().st_size,version+'.0' if key=='App' else '','',512,i)
          for i,(key,name,path) in enumerate(files,1)])
table('Media','DiskId LastSequence DiskPrompt Cabinet VolumeLabel Source',
      'i2 i2 L64 S255 S32 S72','DiskId',[(1,len(files),'','#app.cab','','')])
table('Registry','Registry Root Key Name Value Component_','s72 i2 l255 L255 L0 s72','Registry',[
      ('InstalledMarker',1,r'Software\ArmoryLite','InstalledVersion',version,'Main')])
table('Shortcut','Shortcut Directory_ Name Component_ Target Arguments Description Hotkey Icon_ IconIndex ShowCmd WkDir',
      's72 s72 l128 s72 s72 S255 L255 I2 S72 I2 I2 S72','Shortcut',[
      ('StartShortcut','ProgramMenuFolder','ARMORY~1|Armory Lite','Main','[#App]','','Armory Lite','','armory.ico',0,1,'INSTALLDIR')])
table('RemoveFile','FileKey Component_ FileName DirProperty InstallMode','s72 s72 L255 s72 i2','FileKey',
      [('RemoveDir','Main','','INSTALLDIR',2),
       ('RemoveStartup','Main','ALSTART.LNK|Armory Lite Startup.lnk','StartupFolder',2)])
table('LaunchCondition','Condition Description','s255 l255','Condition',[
      ('Installed OR VersionNT64 >= 603','64-bit Windows is required.'),
      ('Installed OR NOT ARMORY_NEW','A newer version of Armory Lite is already installed.')])
seq=[('LaunchConditions',100),('ValidateProductID',700),('CostInitialize',800),('FileCost',900),
     ('CostFinalize',1000),('InstallValidate',1400),('InstallInitialize',1500),('ProcessComponents',1600),
     ('UnpublishFeatures',1800),('RemoveRegistryValues',2600),('RemoveShortcuts',3200),
     ('RemoveFiles',3500),('RemoveFolders',3600),('InstallFiles',4000),('CreateShortcuts',4500),
     ('WriteRegistryValues',5000),('RegisterUser',6000),('RegisterProduct',6100),('PublishFeatures',6300),
     ('PublishProduct',6400),('InstallFinalize',6600)]
for name,actions in [
    ('InstallExecuteSequence',[('FindRelatedProducts',25)]+seq+[('RemoveExistingProducts',1510)]),
    ('InstallUISequence',[('FindRelatedProducts',25)]+seq[:5]+[('ExecuteAction',1300)]),
    ('AdminExecuteSequence',seq[2:7]+[('InstallAdminPackage',3900),('InstallFiles',4000),('InstallFinalize',6600)]),
    ('AdminUISequence',seq[2:5]+[('ExecuteAction',1300)])]:
    table(name,'Action Condition Sequence','s72 S255 I2','Action',[(a,'',n) for a,n in actions])
def sql(query, record=0):
    view=c_uint()
    check(msi.MsiDatabaseOpenViewW(db,query,byref(view)))
    check(msi.MsiViewExecute(view,record))
    msi.MsiViewClose(view)
    msi.MsiCloseHandle(view)
sql('CREATE TABLE `Icon` (`Name` CHAR(72) NOT NULL, `Data` OBJECT NOT NULL PRIMARY KEY `Name`)')
for name,id,path in [('_Streams','app.cab',work/'app.cab'),('Icon','armory.ico',root/'armory.ico')]:
    rec=msi.MsiCreateRecord(2)
    check(msi.MsiRecordSetStringW(rec,1,id))
    check(msi.MsiRecordSetStreamW(rec,2,str(path)))
    sql(f'INSERT INTO `{name}` (`Name`,`Data`) VALUES (?, ?)',rec)
    msi.MsiCloseHandle(rec)
check(msi.MsiDatabaseCommit(db))
msi.MsiCloseHandle(db)
(work/'setup.msi').replace(output)
check(msi.MsiVerifyPackageW(str(output)))
print('Validated', output,output.stat().st_size,'bytes')
