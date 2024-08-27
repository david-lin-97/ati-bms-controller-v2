/**
 * Add gobals here
 */
var controllerId = null;
var totalCells = null;
var isDataRetrieved = false;
var wifiConnectInterval = null;
var cellConfigurationStatusInterval = null;


/**
 * Initialize functions here.
 */
$(document).ready(function(){
	hideResistanceParamDefault();
	if (sessionStorage.getItem("initDataSave")){
		isDataRetrieved = sessionStorage.getItem("initDataSave"); 	
	}	
	startCurrentReadingInterval();
	getHardwareSettingsInfo();	
	startCellDataReadingInterval();
	getCellConfigurationData();
	
	getUpdateStatus();	
	hideStaticIpLabelDefault();	
	getConnectInfo();	
	$("#connect_wifi").on("click", function(){
		checkCredentials();
	}); 
	$("#disconnect_wifi").on("click", function(){
		disconnectWifi();
	}); 
});   

/**
 * Gets the hardware settings for displaying on the web page.
 */
function getHardwareSettingsInfo()
{
	$.getJSON('/hardwareSettingsInfo', function(data)
	{
		$("#total_cells_id_label").html("Total cells: ");
		$("#total_cells_id").text(data["tc"]);
		totalCells = data["tc"];
		
		$("#controller_id_label").html("Controller Id: ");
		$("#controller_id").text(data["ci"]);
		controllerId = data["ci"];
			
		$("#external_serial_type_label").html("External Serial comm type: ");
		$("#external_serial_type_id").text(data["est"]);
		
		$("#power_supply_type_label").html("Power supply type: ");
		$("#power_supply_type_id").text(data["pst"]);
		
		$("#current_sensory_type_label").html("Current sensor type: ");
		$("#current_sensory_type_id").text(data["cst"]+"-AMP");		

		$("#current_sensor_multiplier_label").html("Current sensor multiplier: ");
		$("#current_sensor_multiplier_id").text(data["csm"]);
		
		$("#down_port_label").html("Down port status: ");
		$("#down_port_id").text(data["dps"]);
		
		$("#auto_terminator_label").html("Auto Terminator status: ");
		$("#auto_terminator_id").text(data["ats"]);		
	});		
	
	if (isDataRetrieved === false){
		setTimeout(function() {
		getInitialCalibrationOffset()},(totalCells+10)*1000);		
		
		setTimeout(function() {
			getCellsFwVersion() },(totalCells+1)*1000);
			
		sessionStorage.setItem("initDataSave",true);
	}		
}

/**
 * Retrieves the selected data options and restarts the controller module
 */
function restartController()
{
	
	if(!confirm('Restarting controller module?')){
		e.preventDefault();
	}	
	var serialTypeOption = document.getElementById("serialType_id").value;	
	var powerTypeOption  = document.getElementById("powerType_id").value;
	var currentSensorTypeOption  = document.getElementById("current_sensor_type_id").value;
	var currentSensorMultiplierOption  = document.getElementById("current_sensor_multiplier_select_id").value;
	
	$.ajax({
		url: '/restartController',
		dataType: 'json',
		method: 'POST',
		cache: false,
		headers: {'serial-type-option': serialTypeOption, 'power-type-option': powerTypeOption, 'current-sensor-type-option' : currentSensorTypeOption, 'current-sensor-multiplier-option': currentSensorMultiplierOption},
		data: {'timestamp': Date.now()}
	});
	
	setTimeout(getRestartUpdateStatus, 2000);		
	
}

function startPairing()
{
	if(!confirm('This will start radio and cell pairing.\n Proceed?')){
		e.preventDefault();
	}		
	$.ajax({
		//url: '/api?command=pst&param1='+controllerId+'&param2=0',
		url: '/api?command=pst&param1=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}


function identifyController()
{
	
	$.ajax({
		url: '/api?command=idt&param1='+controllerId+'&param2=0&param3=100',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}

/**
 * Posts the restart udpate status.
 */
function getRestartUpdateStatus() 
{
    var xhr = new XMLHttpRequest();
    var requestURL = "/restartUpdateStatus";
    xhr.open('POST', requestURL, false);
    xhr.send('restart_update_status');

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.restart_update_status == 1) 
		{
    		// Set the countdown timer time
            restart_seconds = 5;
            // Start the countdown timer
            restartTimer();
        } 
        else if (response.restart_update_status == -1)
		{
            document.getElementById("restart_update_status").innerHTML = "!!! Failed to restart !!!";
        }
    }
}

/**
 * Displays the reboot countdown.
 */
function restartTimer() 
{	
    document.getElementById("restart_update_status").innerHTML = "This page will close shortly, Rebooting in: " + restart_seconds;

    if (--restart_seconds == 0) 
	{
        clearTimeout(restartTimerVar);
        window.location.reload();
    } 
	else 
	{
        restartTimerVar = setTimeout(restartTimer, 1000);
    }
}

/**
 * Gets the measured current readings from the current sensor.
 */
function getCurrentReadings()
{
	$.getJSON('/currentReading',function(data) {
		$("#measured_current_reading").text(data["current_reading"]+' A');
		$("#curren_baseline_low").text(data["baseline_low"]);
		$("#curren_baseline_high").text(data["baseline_high"]);		
	});	
}

function startCurrentReadingInterval()
{
	setInterval(getCurrentReadings, 5000);
}

/**
 * Retrieves the selected data options and restarts the controller module
 */
function calibrateCurrentSensor(event)
{
	if(!confirm('Continue calibrating current sensor?')){
		e.preventDefault();
	}
	
	calibration_status = "";
	
    var xhr = new XMLHttpRequest();
    var requestURL = "/calibrateCurrentSensor";
    xhr.open('GET', requestURL, false);
    xhr.send('current_sensor_calibration_status');	

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.current_sensor_calibration_status == 1) 
		{			
    		document.getElementById("calibrate_update_status").innerHTML = "!!! Current sensor calibration successful !!!";			
        } 
        else
		{			
			document.getElementById("calibrate_update_status").style.color = '#FF0000';
            document.getElementById("calibrate_update_status").innerHTML = "!!! Failed to calibrate current sensor !!!";
        }
    }
}

function startCellDataReadingInterval()
{
	getCellData();
	setInterval(getCellData, 5000);
}

function getCellData() {
  // Use $.getJSON() to retrieve the JSON data
  $.getJSON('/updateCellData', function (data) {
    //console.log(data);
    // Get a reference to the table body element
    const tableBodyCalib = document.getElementById('tableBodyCalib');

    // Loop through the data and create a row for each item
    data.forEach(item => {
    // Create a new table row element
    const row = document.getElementById('row-' + item.cell_id);

    // Check if the row exists
      if (row) {
      	// Get the table data elements for the cell, resistance, temperature, shunt status, and cell loop columns
        const colCell = row.cells[1];
        //const colCellTarget = row.cells[2];
		const colCellOffset = row.cells[3];
        const colResistance = row.cells[6];
        //const colResistanceTarget = row.cells[7];
		const colResistanceOffset = row.cells[8];
        const colTemperature = row.cells[11];
		//const colTemperatureTarget = row.cells[12];
		const colTemperatureOffset = row.cells[13];
        const colShuntStatus = row.cells[16];
        const colCellLoop = row.cells[17];
        const colPostResistance = row.cells[18];
		const colInitialResistance = row.cells[19];
        const colFwVer = row.cells[21];

        // Check if the cell, resistance, temperature, shunt status, or cell loop has changed
        if (colCell.textContent !== item.cell) {
            colCell.textContent = item.cell;          
        }         

		if (colCellOffset.textContent !== item.cell_offset) {
            colCellOffset.textContent = item.cell_offset;          
        } 
		
        if (colResistance.textContent !== item.resistance) {
            colResistance.textContent = item.resistance;          
	    }

		if (colResistanceOffset.textContent !== item.resistance_offset) {
            colResistanceOffset.textContent = item.resistance_offset;          
	    }
		
        if (colTemperature.textContent !== item.temperature) {
            colTemperature.textContent = item.temperature;         
	    }

        if (colTemperatureOffset.textContent !== item.temperature_offset) {
            colTemperatureOffset.textContent = item.temperature_offset;         
	    }
		
        if (colShuntStatus.textContent !== item.shunt_status) {   
            colShuntStatus.textContent = item.shunt_status;
	    
            if (colShuntStatus.textContent !== "INACTIVE") {
		 	    colShuntStatus.style.color = '#FF0000';			
		    } else {
			    colShuntStatus.style.color = '#1d3560';
		    }
        }

        if (colCellLoop.textContent !== item.cell_loop) {
            colCellLoop.textContent = item.cell_loop;

		    if (colCellLoop.textContent !== "INACTIVE") {
		  	    colCellLoop.style.color = '#FF0000';			
		    } else {
			    colCellLoop.style.color = '#0272B7';
		    }			
        }

		if (colPostResistance.textContent !== item.post_resistance){
			colPostResistance.textContent = item.post_resistance;
		}
		
		if (colInitialResistance.textContent !== item.initial_resistance){
			colInitialResistance.textContent = item.initial_resistance;
		}
		

		if (colFwVer.textContent !== item.fw_ver) {
            colFwVer.textContent = item.fw_ver;          
        }        

      // If the row does not exist yet.
      } else {
        // Create a new row for the item and append it to the table
        const newRow = tableBodyCalib.insertRow();
        newRow.id = 'row-' + item.cell_id;

        // Create the table data elements for the cell ID, cell, resistance, temperature, shunt status, and cell loop columns
        const colCellId = newRow.insertCell();
        colCellId.textContent = item.cell_id;

        const colCell = newRow.insertCell();
        colCell.textContent = item.cell;

        const colCellTarget = newRow.insertCell();
		var inputVct = document.createElement('input');
		inputVct.size = 10;
		inputVct.type = "number";
		colCellTarget.appendChild(inputVct);

		const colCellOffset = newRow.insertCell();
        colCellOffset.textContent = item.cell_offset;

		const colVoltCalibrate = newRow.insertCell();
		var buttonVcal = document.createElement('button');
		buttonVcal.setAttribute('type', 'button');
		buttonVcal.innerHTML = "calibrate";
		colVoltCalibrate.appendChild(buttonVcal);
				
		var createClickHandlerVcal = function(){
			return function(){
				//calibrateOffset(38,item.cell_id,inputVct.innerText);
				calibrateOffset(38,item.cell_id,inputVct.value);				
			};
		};
				
		buttonVcal.onclick = createClickHandlerVcal();


		const colVoltCalibReset = newRow.insertCell();
		var buttonVcr = document.createElement('button');
		buttonVcr.setAttribute('type', 'button');
		buttonVcr.innerHTML = "clear offset";
		colVoltCalibReset.appendChild(buttonVcr);
				
		var createClickHandlerVcr = function(){
			return function(){
				resetCalibOffset(38,item.cell_id);				
			};
		};
				
		buttonVcr.onclick = createClickHandlerVcr();

        
//------------------------------------------------------------------//

        const colResistance = newRow.insertCell();
        colResistance.textContent = item.resistance;

		const colResistanceTarget = newRow.insertCell();
		var inputRct = document.createElement('input');
		inputRct.size = 10;
		inputRct.type = "number";
		colResistanceTarget.appendChild(inputRct);	

        const colResistanceOffset = newRow.insertCell();
        colResistanceOffset.textContent = item.resistance_offset;

		const colResCalibrate = newRow.insertCell();
		var buttonRcal = document.createElement('button');
		buttonRcal.setAttribute('type', 'button');
		buttonRcal.innerHTML = "calibrate";
		colResCalibrate.appendChild(buttonRcal);
				
		var createClickHandlerRcal = function(){
			return function(){
				calibrateOffset(40,item.cell_id, inputRct.value);		
			};
		};
				
		buttonRcal.onclick = createClickHandlerRcal();


        const colResCalibReset = newRow.insertCell();
		var buttonRcr = document.createElement('button');
		buttonRcr.setAttribute('type', 'button');
		buttonRcr.innerHTML = "clear offset";
		colResCalibReset.appendChild(buttonRcr);
				
		var createClickHandlerRcr = function(){
			return function(){
				resetCalibOffset(40,item.cell_id);		
			};
		};
				
		buttonRcr.onclick = createClickHandlerRcr();


//------------------------------------------------------------------//

        const colTemperature = newRow.insertCell();
        colTemperature.textContent = item.temperature;

		const colTemperatureTarget = newRow.insertCell();
		var inputTct = document.createElement('input');
		inputTct.size = 10;
		inputTct.type = "number";
		colTemperatureTarget.appendChild(inputTct);	

        const colTemperatureOffset = newRow.insertCell();
        colTemperatureOffset.textContent = item.temperature_offset;

		const colTempCalibrate = newRow.insertCell();
		var buttonTcal = document.createElement('button');
		buttonTcal.setAttribute('type', 'button');
		buttonTcal.innerHTML = "calibrate";
		colTempCalibrate.appendChild(buttonTcal);
				
		var createClickHandlerTcal = function(){
			return function(){
				calibrateOffset(39,item.cell_id, inputTct.value);				
			};
		};
				
		buttonTcal.onclick = createClickHandlerTcal();


		const colTempCalibReset = newRow.insertCell();
		var buttonTcr = document.createElement('button');
		buttonTcr.setAttribute('type', 'button');
		buttonTcr.innerHTML = "clear offset";
		colTempCalibReset.appendChild(buttonTcr);
				
		var createClickHandlerTcr = function(){
			return function(){
				resetCalibOffset(39,item.cell_id);				
			};
		};
				
		buttonTcr.onclick = createClickHandlerTcr();


//------------------------------------------------------------------//

        const colShuntStatus = newRow.insertCell();
        colShuntStatus.textContent = item.shunt_status;
        if (colShuntStatus.textContent !== "INACTIVE") {
		  	colShuntStatus.style.color = '#FF0000';			
		} else {
			colShuntStatus.style.color = '#0272B7';
		}

        const colCellLoop = newRow.insertCell();
        colCellLoop.textContent = item.cell_loop;
        if (colCellLoop.textContent !== "INACTIVE") {
		  	colCellLoop.style.color = '#FF0000';			
		  } else {
			colCellLoop.style.color = '#0272B7';
		}
		
		const colPostResistance = newRow.insertCell();
        colPostResistance.textContent = item.post_resistance;		
		
		const colInitialResistance = newRow.insertCell();
        colInitialResistance.textContent = item.initial_resistance;		
		
		
		const colReset = newRow.insertCell();
		var button = document.createElement('button');
		button.setAttribute('type', 'button');
		button.innerHTML = "Reset";
		colReset.appendChild(button);
				
		var createClickHandler = function(){
			return function(){
				resetCell(item.cell_id);				
			};
		};
		
		//colReset.onclick = createClickHandler();
		button.onclick = createClickHandler();
		
		
		const colFwVer = newRow.insertCell();
        colFwVer.textContent = item.fw_ver;			
											
      }
    });
  })
    .fail(function (error) {
      console.error(error);
    });
}


function resetCell(id)
{	
	if(!confirm('Resetting cell id:'+id+' ?')){
		e.preventDefault();
	}
	console.log('Resetting cell id:'+id);
	$.ajax({
	url: '/api?command=rst&param1='+controllerId+'&param2='+id,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCalibOffset(config, id)
{	
	console.log('reset calibration offset of config '+config+' with cell id: '+id);	
	$.ajax({
	url: '/api?command=ccl&param1='+controllerId+'&param2='+id+'&param3='+config,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCells()
{
	if(!confirm('Resetting all cells?')){
		e.preventDefault();
	}		
	$.ajax({
		url: '/api?command=rst&param1='+controllerId+'&param2=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}

function calibrateOffset(config, id, value)
{
	if (value == ""){
		alert("Target value should not be empty!");
	}else{
		console.log('Calibration offset of config '+config+' with cell id: '+id+' value: '+value);	
		
		$.ajax({
		url: '/api?command=cal&param1='+controllerId+'&param2='+id+'&param3='+config+'&param4='+value,
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
		});
	}	
	
}

function getInitialCalibrationOffset()
{
	 		
	$.ajax({
		url: '/api?command=cal&param1='+controllerId+'&param2=0&param3=0&param4=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});
		
}

function getCellsFwVersion()
{
			
	$.ajax({
		url: '/api?command=ver&param1='+controllerId+'&param2=1',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
	
	//setTimeout(function() {
		//window.location.reload()},(totalCells+1)*1000);	
}

/**
 * Shows / Hide the static ip, subnet mask and gateway
 */
function showManualSetup(checked)
{
		if (checked === true){
			$("#cell_id").fadeIn();
			$("#resistanceValue_id").fadeIn();
			//$("#gateway_id").fadeIn();
		} else {
			$("#cell_id").fadeOut();
			$("#resistanceValue_id").fadeOut();
			//$("#gateway_id").fadeOut();
		}
}

function hideResistanceParamDefault()
{
	$("#cell_id").fadeOut();
	$("#resistanceValue_id").fadeOut();	
}

function updateResistance()
{
	var checkbox = document.getElementById("ResistanceCheckbox_id");
	var cellId = document.getElementById("cell_id").value;
	var configType = document.getElementById("resistanceType_id").value;
	var resistnaceValue = document.getElementById("resistanceValue_id").value;
	var configTypeString;
	console.log("cellId: "+cellId+" configType: "+configType+" resistnaceValue: "+resistnaceValue);
	if (configType == 42){
		configTypeString = 'post';
	}else if (configType == 43){
		configTypeString = 'initial';
	}
		
	
	if (checkbox.checked){	    	

		if(!confirm('This will update '+configTypeString+' resistance of cell id: '+cellId+'.\n Proceed?')){
				e.preventDefault();
		}
		
		$.ajax({
			url: '/api?command=cal&param1='+controllerId+'&param2='+cellId+'&param3='+configType+'&param4='+resistnaceValue,
			dataType: 'json',
			method: 'POST',
			cache: false,		
			data: {'timestamp': Date.now()}
		});
	}else{		
		
		if(!confirm('This will update '+configTypeString+' resistance of ALL cell modules.\n Proceed?')){
			e.preventDefault();
		}
		
		$.ajax({
			url: '/api?command=cal&param1='+controllerId+'&param2='+0+'&param3='+configType+'&param4='+0,
			dataType: 'json',
			method: 'POST',
			cache: false,		
			data: {'timestamp': Date.now()}
		});
	}		
}

/**
 * Gets file name and size for display on the web page.
 */        
function getFileInfo() 
{
    var x = document.getElementById("selected_file");
    var file = x.files[0];

    document.getElementById("file_info").innerHTML = "<h4>File: " + file.name + "<br>" + "Size: " + file.size + " bytes</h4>";
}

/**
 * Handles the firmware update.
 */
function updateFirmware() 
{
    // Form Data
    var formData = new FormData();
    var fileSelect = document.getElementById("selected_file");
    
    if (fileSelect.files && fileSelect.files.length == 1) 
	{
        var file = fileSelect.files[0];
        formData.set("file", file, file.name);
        document.getElementById("ota_update_status").innerHTML = "Uploading " + file.name + ", Firmware Update in Progress...";

        // Http Request
        var request = new XMLHttpRequest();

        request.upload.addEventListener("progress", updateProgress);
        request.open('POST', "/OTAupdate");
        request.responseType = "blob";
        request.send(formData);
    } 
	else 
	{
        window.alert('Select A File First')
    }
}

/**
 * Progress on transfers from the server to the client (downloads).
 */
function updateProgress(oEvent) 
{
    if (oEvent.lengthComputable) 
	{
        getUpdateStatus();
    } 
	else 
	{
        window.alert('total size is unknown')
    }
}

/**
 * Posts the firmware udpate status.
 */
function getUpdateStatus() 
{
    var xhr = new XMLHttpRequest();
    var requestURL = "/OTAstatus";
    xhr.open('POST', requestURL, false);
    xhr.send('ota_update_status');

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);
						
	 	document.getElementById("latest_firmware").innerHTML = response.firware_ver + " Build date:" + response.compile_date

		// If flashing was complete it will return a 1, else -1
		// A return of 0 is just for information on the Latest Firmware request
        if (response.ota_update_status == 1) 
		{
    		// Set the countdown timer time
            seconds = 5;
            // Start the countdown timer
            otaRebootTimer();
        } 
        else if (response.ota_update_status == -1)
		{
            document.getElementById("ota_update_status").innerHTML = "!!! Upload Error !!!";
        }

		if (response.dummy_data == 1){
			document.getElementById("index_title").innerHTML = "Socius Technology - Dummy data!!!";
			document.getElementById("index_title").style.color = '#FF0000';
		} else {
			document.getElementById("index_title").innerHTML = "Socius Technology";
		}
    }
}

/**
 * Displays the reboot countdown.
 */
function otaRebootTimer() 
{	
    document.getElementById("ota_update_status").innerHTML = "OTA Firmware Update Complete. This page will close shortly, Rebooting in: " + seconds;

    if (--seconds == 0) 
	{
        clearTimeout(otaTimerVar);
        window.location.reload();
    } 
	else 
	{
        otaTimerVar = setTimeout(otaRebootTimer, 1000);
    }
}


/**
 * Clears the connection status interval.
 */
function stopWifiConnectStatusInterval()
{
	if (wifiConnectInterval != null)
	{
		clearInterval(wifiConnectInterval);
		wifiConnectInterval = null;
	}
}

/**
 * Gets the WiFi connection status.
 */
function getWifiConnectStatus()
{
	var xhr = new XMLHttpRequest();
	var requestURL = "/wifiConnectStatus";
	xhr.open('POST', requestURL, false);
	xhr.send('wifi_connect_status');
	
	if (xhr.readyState == 4 && xhr.status == 200)
	{
		var response = JSON.parse(xhr.responseText);
		
		document.getElementById("wifi_connect_status").innerHTML = "Connecting...";
		
		if (response.wifi_connect_status == 2)
		{
			document.getElementById("wifi_connect_status").innerHTML = "<h4 class='rd'>Failed to Connect. Please check your AP credentials and compatibility</h4>";
			stopWifiConnectStatusInterval();
		}
		else if (response.wifi_connect_status == 3)
		{
			document.getElementById("wifi_connect_status").innerHTML = "<h4 class='gr'>Connection Success!</h4>";
			stopWifiConnectStatusInterval();
			getConnectInfo();			
		}
	}
}

/**
 * Starts the interval for checking the connection status.
 */
function startWifiConnectStatusInterval()
{
	wifiConnectInterval = setInterval(getWifiConnectStatus, 2800);
}

/**
 * Connect WiFi function called using the SSID and password entered into the text fields.
 */
function connectWifi()
{
	// Get the SSID and password
	selectedSSID = $("#connect_ssid").val();
	pwd = $("#connect_pass").val();
	isStaticEnabled = $("#Static_Enabled_id").val();	
	staticip = $("#static_id").val();
	netmask = $("#netmask_id").val();
	gateway = $("#gateway_id").val();
	
	$.ajax({
		url: '/wifiConnect',
		dataType: 'json',
		method: 'POST',
		cache: false,
		headers: {'my-connect-ssid': selectedSSID, 'my-connect-pwd': pwd, 'my-connect-static_ip':staticip, 'my-connect-netmask':netmask, 'my-connect-gateway':gateway },
		data: {'timestamp': Date.now()}
	});
	
	startWifiConnectStatusInterval();
}

/**
 * Checks credentials on connect_wifi button click.
 */
function checkCredentials()
{
	errorList = "";
	credsOk = true;
	
	selectedSSID = $("#connect_ssid").val();
	pwd = $("#connect_pass").val();
	
	if (selectedSSID == "")
	{
		errorList += "<h4 class='rd'>SSID cannot be empty!</h4>";
		credsOk = false;
	}
	if (pwd == "")
	{
		errorList += "<h4 class='rd'>Password cannot be empty!</h4>";
		credsOk = false;
	}
	
	if (credsOk == false)
	{
		$("#wifi_connect_credentials_errors").html(errorList);
	}
	else
	{
		$("#wifi_connect_credentials_errors").html("");
		connectWifi();    
	}
}


/**
 * Shows the WiFi password if the box is checked.
 */
function showPassword()
{
	var x = document.getElementById("connect_pass");
	
	if (x.type === "password")
	{
		x.type = "text";
	}
	else
	{
		x.type = "password";
	}
}

/**
 * Shows / Hide the static ip, subnet mask and gateway
 */
function showStaticIpLabel(checked)
{
		if (checked === true){
			$("#static_id").fadeIn();
			$("#netmask_id").fadeIn();
			$("#gateway_id").fadeIn();
		} else {
			$("#static_id").fadeOut();
			$("#netmask_id").fadeOut();
			$("#gateway_id").fadeOut();
		}
}
/**
 * Hide the static ip, subnet mask and gateway by default
 */
function hideStaticIpLabelDefault()
{
	$("#static_id").fadeOut();
	$("#netmask_id").fadeOut();
	$("#gateway_id").fadeOut();		
}

/**
 * Static ip address checkbox.
 */
function staticIpAddressEnable()
{
	var y = document.querySelector('dhcp_enable_checkbox_id') !== null;
	console.log(y);		
}

/**
 * Gets the connection information for displaying on the web page.
 */
function getConnectInfo()
{
	$.getJSON('/wifiConnectInfo', function(data)
	{
		$("#connected_ap_label").html("Connected to: ");
		$("#connected_ap").text(data["ap"]);
		
		$("#ip_address_label").html("IP Address: ");
		$("#wifi_connect_ip").text(data["ip"]);
		
		$("#netmask_label").html("Netmask: ");
		$("#wifi_connect_netmask").text(data["netmask"]);
		
		$("#gateway_label").html("Gateway: ");
		$("#wifi_connect_gw").text(data["gw"]);
		
		$("#rssi_label").html("RSSI: ");
		$("#rssi").text(data["rssi"]);						
					
		document.getElementById('disconnect_wifi').style.display = 'block';
	});
	
	
}

/**
 * Disconnects Wifi once the disconnect button is pressed and reloads the web page.
 */
function disconnectWifi()
{
	if(!confirm('Disconnecting wifi?')){
		e.preventDefault();
	}
		
	$.ajax({
		url: '/wifiDisconnect',
		dataType: 'json',
		method: 'DELETE',
		cache: false,
		data: { 'timestamp': Date.now() }
	});
	// Update the web page
	setTimeout("location.reload(true);", 2000);
}

/**
 * Shows the user password if the box is checked.
 */
function showUserPassword()
{

	var x = document.getElementById("old_user_password");
	var y = document.getElementById("new_user_password");
	var z = document.getElementById("verify_user_password");
	
	
	if (x.type === "password")
	{
		x.type = "text";
		y.type = "text";
		z.type = "text";
	}
	else
	{
		x.type = "password";
		y.type = "password";
		z.type = "password";
	}
}

/**
 * Checks credentials on basic authentication info
 */
function checkBasicAuthenticationInfo()
{	
	//selectedUserName = $("#user_name").val();
	oldPass = $("#old_user_password").val();
	newPass = $("#new_user_password").val();
	verifyPass = $("#verify_user_password").val();
	
	//if (selectedUserName == "")
	//{
		//errorList += "<h4 class='rd'>username cannot be empty.</h4>";
		//credsOk = false;		
	//}
	if (oldPass == "" || newPass == "" || verifyPass == "")
	{	
		alert("All password fields cannot be empty!");
	} 
	else if (newPass != verifyPass)
	{
		alert("Cannot confirm password. Try again!");
	} 		
	else
	{		
		updateBasicAuthInfo();    
	}
}

/**
 * Update the basic authentication username and password entered into the text fields.
 */
function updateBasicAuthInfo()
{
	
	if(!confirm('This will change username and password. Incase forgotten username or password, refer to manual to reset to default settings. \n\rProceed?')){
		e.preventDefault();
	}
	// Get the username and password
	//selectedUserName = $("#user_name").val();
	selectedUserName = "admin";
	//selectedPassword = $("#user_password").val();
	oldPass = $("#old_user_password").val();
	newPass = $("#new_user_password").val();
	verifyPass = $("#verify_user_password").val();	
	
	$.ajax({
		url: '/basicAuthentication',
		dataType: 'json',
		method: 'POST',
		cache: false,
		headers: {'user_name': selectedUserName, 'old_user_password': oldPass,'new_user_password':newPass, 'verify_user_password': verifyPass },
		data: {'timestamp': Date.now()}
	});
	
	//startWifiConnectStatusInterval();
	setTimeout(getUserPasswordUpdateStatus, 2000);
}

/**
 * Posts the restart udpate status.
 */
function getUserPasswordUpdateStatus() 
{
    var xhr = new XMLHttpRequest();
    var requestURL = "/userPasswordUpdateStatus";
    xhr.open('POST', requestURL, false);
    xhr.send('user_password_status');

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.user_password_status == 3) 
		{
    		// Set the countdown timer time
            restart_seconds = 5;
            // Start the countdown timer
            userPasswprdrestartTimer();
        } 
        else if (response.user_password_status == 1)
		{
            document.getElementById("user_password_status").innerHTML = "<h4 class='rd'>Old password is invalid. Try again!</h4>";
        }
		else if (response.user_password_status == 2)
		{
            document.getElementById("user_password_status").innerHTML = "<h4 class='rd'>Failed to save new password. Try again!</h4>";
        }
		
    }
}

/**
 * Displays the reboot countdown.
 */
function userPasswprdrestartTimer() 
{	
    document.getElementById("user_password_status").innerHTML = "This page will close shortly, Rebooting in: " + restart_seconds;

    if (--restart_seconds == 0) 
	{
        clearTimeout(restartTimerVar);
        window.location.reload();
    } 
	else 
	{
        restartTimerVar = setTimeout(userPasswprdrestartTimer, 1000);
    }
}

function getCellConfigurationData()
{
	$.getJSON('/getCellConfigurationData', function(data)
	{		
		
		document.getElementById("max_cell_voltage_id").value=data["max_cell_voltage"];
		document.getElementById("min_cell_voltage_id").value=data["min_cell_voltage"];
		document.getElementById("sleep_voltage_threshold_id").value=data["sleep_voltage_threshold"];
		document.getElementById("cell_balance_threshold_id").value=data["cell_balance_threshold"];
		document.getElementById("high_cell_resistance_id").value=data["high_cell_resistance"];
		document.getElementById("max_cell_temperature_id").value=data["max_cell_temperature"];
		document.getElementById("min_cell_temperature_id").value=data["min_cell_temperature"];
		document.getElementById("shunt_temperature_threshold_id").value=data["shunt_temperature_threshold"];
		document.getElementById("temperature_hysteresis_id").value=data["temperature_hysteresis"];
		document.getElementById("voltage_hysteresis_id").value=data["voltage_hysteresis"]; 							
	});	
}

function updateConfigCells()
{
	if(!confirm('This will update configurations of all cells. Proceed?')){
		e.preventDefault();
	}
	
	var button = document.getElementById("update_cell_config_button_id");
	button.disabled = true;
	
	//var max_cell_voltage_value = document.getElementById("max_cell_voltage_id").value;
	//console.log("max_cell_voltage_value: "+max_cell_voltage_value);	
	
	$.ajax({
		url: '/updateCellConfiguration',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		headers: {'max_cell_voltage': document.getElementById("max_cell_voltage_id").value,
		          'min_cell_voltage': document.getElementById("min_cell_voltage_id").value,
				  'sleep_voltage_threshold': document.getElementById("sleep_voltage_threshold_id").value,
				  'cell_balance_threshold': document.getElementById("cell_balance_threshold_id").value,
		          'high_cell_resistance': document.getElementById("high_cell_resistance_id").value,
                  'max_cell_temperature': document.getElementById("max_cell_temperature_id").value,
                  'min_cell_temperature': document.getElementById("min_cell_temperature_id").value,
                  'shunt_temperature_threshold': document.getElementById("shunt_temperature_threshold_id").value,
                  'temperature_hysteresis': document.getElementById("temperature_hysteresis_id").value,
                  'voltage_hysteresis': document.getElementById("voltage_hysteresis_id").value,
		          },
		data: {'timestamp': Date.now()}
	});	
			
	startCellConfigurationStatusInterval();
	
}

function startCellConfigurationStatusInterval()
{
	cellConfigurationStatusInterval = setInterval(getCellConfigurationStatus, 1000);
}

function getCellConfigurationStatus()
{
	var xhr = new XMLHttpRequest();
	var requestURL = "/cellConfigurationStatus";
	xhr.open('POST', requestURL, false);
	xhr.send('cell_configuration_status');
	
	if (xhr.readyState == 4 && xhr.status == 200)
	{
		var response = JSON.parse(xhr.responseText);		
		document.getElementById("cell_configuration_status").innerHTML = "Configuring all cells. Please wait.";						
		if (response.cell_configuration_status == 0)
		{
			document.getElementById("cell_configuration_status").innerHTML = "<h4 class='gr'>Configuration complete!</h4>";
			clearInterval(cellConfigurationStatusInterval);
			cellConfigurationStatusInterval = null;
			var button = document.getElementById("update_cell_config_button_id");
			button.disabled = false;
		}
	}
}


