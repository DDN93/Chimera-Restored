# SPDX-License-Identifier: GPL-3.0-only
# The only console output is the raw Ed25519 public key. The private PKCS#8 PEM stays here.
[CmdletBinding()]
param (
    [string] $KeyDirectory = (Join-Path $env:LOCALAPPDATA 'Chimera-Restored/publisher')
)
$ErrorActionPreference = 'Stop'
$signerSid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User
$keyFolder = [IO.Path]::GetFullPath($KeyDirectory)
$keyFile = Join-Path $keyFolder 'collections-ed25519.pem'
if (!(Test-Path -LiteralPath $keyFolder)) {
    [IO.Directory]::CreateDirectory($keyFolder) | Out-Null
    $acl = [System.Security.AccessControl.DirectorySecurity]::new()
    $acl.SetAccessRuleProtection($true, $false)
    $acl.SetOwner($signerSid)
    $rule = [System.Security.AccessControl.FileSystemAccessRule]::new(
        $signerSid, 'FullControl', 'ContainerInherit, ObjectInherit', 'None', 'Allow')
    $acl.AddAccessRule($rule)
    Set-Acl -LiteralPath $keyFolder -AclObject $acl
}
$folder = Get-Item -LiteralPath $keyFolder
if (!$folder.PSIsContainer -or ($folder.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'The signing key requires a private non-linked directory.'
}
$acl = Get-Acl -LiteralPath $keyFolder
$entries = @($acl.GetAccessRules($true, $true, [System.Security.Principal.SecurityIdentifier]))
if (!$acl.AreAccessRulesProtected -or $acl.GetOwner([System.Security.Principal.SecurityIdentifier]) -ne $signerSid -or
    $entries.Count -ne 1 -or $entries[0].IdentityReference -ne $signerSid -or
    $entries[0].AccessControlType -ne 'Allow' -or
    !($entries[0].InheritanceFlags -band [System.Security.AccessControl.InheritanceFlags]::ObjectInherit)) {
    throw 'The directory must grant inheritable access exclusively to the publishing account.'
}
# wx leaves an existing signing key intact, including on repeated or concurrent runs.
$generate = @'
const fs = require('node:fs');
const crypto = require('node:crypto');
const pair = crypto.generateKeyPairSync('ed25519');
fs.writeFileSync(process.argv[1], pair.privateKey.export({type:'pkcs8',format:'pem'}), {flag:'wx', mode:0o600});
console.log(Buffer.from(pair.publicKey.export({format:'jwk'}).x,'base64url').toString('hex'));
'@
& node -e $generate $keyFile
if ($LASTEXITCODE) {throw 'Key creation failed. An existing key must be reused.'}
