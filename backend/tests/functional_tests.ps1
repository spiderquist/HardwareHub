$ErrorActionPreference = "Stop"

$root = (Resolve-Path (Join-Path $PSScriptRoot "../..")).Path
$exe = Join-Path $root "backend/build/Debug/hardwarehub.exe"
$baseUrl = "http://127.0.0.1:8080"
$testRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("HardwareHub-" + [guid]::NewGuid())
$script:server = $null
$script:passed = 0

function Check($condition, $message) {
    if (-not $condition) {
        throw $message
    }
}

function Pass($name) {
    $script:passed++
    Write-Host "PASSED: $name" -ForegroundColor Green
}

function Api {
    param(
        [string]$Path,
        [string]$Method = "GET",
        $Session = $null,
        $Body = $null,
        [int[]]$Expected = @(200)
    )

    $parameters = @{
        Uri = "$baseUrl$Path"
        Method = $Method
        UseBasicParsing = $true
        TimeoutSec = 15
    }

    if ($null -ne $Session) {
        $parameters.WebSession = $Session
    }

    if ($null -ne $Body) {
        $parameters.ContentType = "application/json"
        $parameters.Body = ConvertTo-Json -InputObject $Body -Depth 10
    }

    try {
        $response = Invoke-WebRequest @parameters
        $status = [int]$response.StatusCode
    }
    catch {
        if ($null -eq $_.Exception.Response) {
            throw
        }

        $status = [int]$_.Exception.Response.StatusCode

        Check ($Expected -contains $status) "$Method $Path returned $status"
        return
    }

    Check ($Expected -contains $status) "$Method $Path returned $status"

    if ($response.Content) {
        return ($response.Content | ConvertFrom-Json)
    }
}

function Start-TestServer {
    $script:server = Start-Process `
        -FilePath $exe `
        -WorkingDirectory $testRoot `
        -PassThru `
        -RedirectStandardOutput (Join-Path $testRoot "stdout.log") `
        -RedirectStandardError (Join-Path $testRoot "stderr.log")

    for ($i = 0; $i -lt 50; $i++) {
        if ($script:server.HasExited) {
            throw "Backend exited unexpectedly"
        }

        try {
            $health = Api "/api/health"

            if ($health.status -eq "ok") {
                return
            }
        }
        catch {
            Start-Sleep -Milliseconds 200
        }
    }

    throw "Backend did not start"
}

function Stop-TestServer {
    if ($null -ne $script:server) {
        if (-not $script:server.HasExited) {
            Stop-Process -Id $script:server.Id -Force
            $script:server.WaitForExit()
        }

        $script:server = $null
    }
}

Check (Test-Path $exe) "Build the backend first"

if (Get-NetTCPConnection -LocalPort 8080 -State Listen -ErrorAction SilentlyContinue) {
    throw "Port 8080 is busy. Stop the running backend."
}

try {
    $dataDirectory = Join-Path $testRoot "backend/data"

    New-Item -ItemType Directory -Path $dataDirectory -Force | Out-Null

    Copy-Item `
        (Join-Path $root "backend/data/products.json") `
        (Join-Path $dataDirectory "products.json")

    Start-TestServer

    $customer = New-Object Microsoft.PowerShell.Commands.WebRequestSession
    $second = New-Object Microsoft.PowerShell.Commands.WebRequestSession

    $password = "FunctionalTest-" + [guid]::NewGuid().ToString("N")

    Api "/api/health" | Out-Null
    Pass "API health"

    $products = @(Api "/api/products")

    Check ($products.Count -gt 0) "Catalog is empty"
    Pass "Product catalog"

    $product = $products | Where-Object { $_.stock -ge 2 } | Select-Object -First 1

    Check ($null -ne $product) "No product in stock"

    $details = Api "/api/products/$($product.id)"

    Check ($details.id -eq $product.id) "Wrong product"
    Pass "Product details"

    Api "/api/products/99999999" -Expected 404 | Out-Null
    Pass "Missing product"

    Api "/api/orders" -Expected 401 | Out-Null
    Pass "Unauthorized order access"

    $registered = Api "/api/auth/register" -Method POST -Session $customer -Body @{
        name = "Functional Customer"
        email = "customer@example.com"
        password = $password
    } -Expected @(200, 201)

    Check ($registered.user.role -eq "customer") "Wrong default role"
    Pass "Customer registration"

    $me = Api "/api/auth/me" -Session $customer

    Check ($me.user.email -eq "customer@example.com") "Wrong account"
    Pass "Current user"

    Api "/api/admin/products" -Session $customer -Expected 403 | Out-Null
    Pass "Customer admin access denied"

    $created = Api "/api/orders" -Method POST -Session $customer -Body @{
        items = @(
            @{
                productId = $product.id
                quantity = 2
                price = 1
            }
        )
    } -Expected 201

    Check ($created.order.total -eq ($product.price * 2)) "Incorrect total"
    Pass "Order creation and server price"

    $orderId = $created.order.id

    $updated = Api "/api/products/$($product.id)"

    Check ($updated.stock -eq ($product.stock - 2)) "Incorrect stock"
    Pass "Stock update"

    $history = @(Api "/api/orders" -Session $customer)

    Check ($history.id -contains $orderId) "Order missing"
    Pass "Order history"

    Api "/api/orders" -Method POST -Session $customer -Body @{
        items = @()
    } -Expected 400 | Out-Null

    Pass "Empty order rejected"

    Api "/api/orders" -Method POST -Session $customer -Body @{
        items = @(
            @{
                productId = $product.id
                quantity = $updated.stock + 1
            }
        )
    } -Expected 409 | Out-Null

    $unchanged = Api "/api/products/$($product.id)"

    Check ($unchanged.stock -eq $updated.stock) "Failed order changed stock"
    Pass "Insufficient stock rejected"

    Api "/api/auth/logout" -Method POST -Session $customer | Out-Null

    Api "/api/orders" -Session $customer -Expected 401 | Out-Null
    Pass "Logout"

    Api "/api/auth/login" -Method POST -Session $customer -Body @{
        email = "customer@example.com"
        password = $password
    } | Out-Null

    Pass "Customer login"

    Api "/api/auth/register" -Method POST -Session $second -Body @{
        name = "Functional Admin"
        email = "admin@example.com"
        password = $password
    } -Expected @(200, 201) | Out-Null

    $otherHistory = @(Api "/api/orders" -Session $second)

    Check ($otherHistory.Count -eq 0) "Other customer can see orders"
    Pass "Order history isolation"

    Stop-TestServer

    $usersPath = Join-Path $dataDirectory "users.json"
    $raw = Get-Content $usersPath -Encoding UTF8 -Raw
    $users = ConvertFrom-Json -InputObject $raw

    if ($raw.TrimStart().StartsWith("[")) {
        $accounts = @($users)
        $document = $accounts
    }
    elseif ($null -ne $users.users) {
        $accounts = @($users.users)
        $document = $users
    }
    else {
        throw "Unknown users.json format"
    }

    $adminAccount = $accounts | Where-Object { $_.email -eq "admin@example.com" }

    Check ($null -ne $adminAccount) "Admin account not found"

    $adminAccount.role = "admin"

    [System.IO.File]::WriteAllText(
        $usersPath,
        (ConvertTo-Json -InputObject $document -Depth 20),
        [System.Text.UTF8Encoding]::new($false)
    )

    Start-TestServer

    $admin = New-Object Microsoft.PowerShell.Commands.WebRequestSession

    $login = Api "/api/auth/login" -Method POST -Session $admin -Body @{
        email = "admin@example.com"
        password = $password
    }

    Check ($login.user.role -eq "admin") "Admin login failed"
    Pass "Administrator login"

    $adminProducts = @(Api "/api/admin/products" -Session $admin)

    Check ($adminProducts.Count -gt 0) "Admin catalog is empty"
    Pass "Administrator catalog"

    $newProduct = @{
        name = "Functional Test SSD"
        brand = "Test"
        category = "Storage"
        description = "Functional test product"
        price = 5000
        stock = 10
        specs = @("1 TB")
    }

    $result = Api "/api/admin/products" -Method POST -Session $admin -Body $newProduct -Expected 201

    $id = $result.product.id

    Check ($id -gt 0) "Product creation failed"
    Pass "Administrator product creation"

    $newProduct.price = 6000

    Api "/api/admin/products/$id" -Method PUT -Session $admin -Body $newProduct | Out-Null

    $edited = Api "/api/products/$id"

    Check ($edited.price -eq 6000) "Product update failed"
    Pass "Administrator product update"

    Api "/api/admin/products/$id" -Method DELETE -Session $admin | Out-Null

    Api "/api/products/$id" -Expected 404 | Out-Null
    Pass "Administrator product deletion"

    $allOrders = @(Api "/api/admin/orders" -Session $admin)

    Check ($allOrders.id -contains $orderId) "Order not saved"
    Pass "Order persistence after restart"

    Api "/api/admin/orders/$orderId" -Method PUT -Session $admin -Body @{
        status = "completed"
    } | Out-Null

    $allOrders = @(Api "/api/admin/orders" -Session $admin)

    $completedOrder = $allOrders | Where-Object { $_.id -eq $orderId }

    Check ($completedOrder.status -eq "completed") "Status update failed"
    Pass "Administrator order status"

    Write-Host ""
    Write-Host "ALL $script:passed FUNCTIONAL TESTS PASSED" -ForegroundColor Green
}
finally {
    Stop-TestServer

    if (Test-Path $testRoot) {
        Remove-Item $testRoot -Recurse -Force
    }
}